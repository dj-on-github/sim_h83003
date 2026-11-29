#!/usr/bin/env python3
"""Tests artista180download against a machine made of Python.

    python3 host/test_artista180download.py [-v]

There is no artista on the bench here, so this builds the far end: a pty
whose master is driven by a model of the sewing machine's boot ROM protocol,
the application's bridge to the embroidery module, and the module's own ROM
behind it. The tool is run as a program against the slave, which is a serial
port as far as open() and termios are concerned.

The model is written from the same sources as the tool (the reconstructed
boot ROMs and the session sequence of the machine's PC software), so it
checks that the tool does what it means to, byte for byte on the wire -- not
that a real machine agrees. What it does pin down:

  * the echo discipline, hex operands, 'N' / 'R' / 'r' / 'L' replies
  * finding the machine at whatever rate it was left at
  * the rate change: J, "BOS" at the new rate, "EB", and the host really
    having changed its own rate (read back from the pty's termios)
  * opening and closing the module session, and noticing one left open
  * the card check, the boot window with its discarded first byte, the hex
    fallback when 'N' is refused, a page cut short and retried
"""
import os
import pty
import select
import subprocess
import sys
import tempfile
import termios
import threading
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "artista180download")
BRR_RATE = {0x11: 19200, 0x08: 38400, 0x05: 57600, 0x02: 115200}
SPEED = {getattr(termios, "B%d" % r): r for r in (4800, 9600, 19200, 38400,
                                                  57600, 115200)}


def pattern(tag, addr):
    """A byte for every address, different for each memory."""
    return ((addr * 2654435761 + tag * 40503) >> 11) & 0xFF


class Memory(object):
    def __init__(self, tag, fixed):
        self.tag = tag
        self.fixed = {}
        for base, data in fixed.items():
            for i, b in enumerate(data):
                self.fixed[base + i] = b

    def __getitem__(self, addr):
        addr &= 0xFFFFFF
        return self.fixed.get(addr, pattern(self.tag, addr))

    def span(self, lo, hi):
        return bytes(self[a] for a in range(lo, hi))


class Eeprom(object):
    """A 24Cxx on two wires, seen from the bus: start, stop, a control byte,
    a word address, sequential reads. It can only pull SDA low."""

    def __init__(self, control=0x50, size=256):
        self.control = control
        self.data = bytes((0x30 + 7 * i) & 0xFF for i in range(size))
        self.pull = False            # holding SDA low
        self.sda = self.scl = True
        self.state = "idle"
        self.shift = self.bits = 0
        self.pointer = 0
        self.reading = False
        self.next_pull = False
        self.starts = self.stops = 0
        self.written = []            # a data byte in a write: must not happen

    def lines(self, sda, scl):
        """The bus as it now stands, [sda] being what the master alone would
        make it."""
        if self.scl and scl and self.sda and not sda:
            self.starts += 1
            self.state, self.bits, self.shift = "control", 0, 0
            self.pull = False
        elif self.scl and scl and not self.sda and sda:
            self.stops += 1
            self.state = "idle"
            self.pull = False
        elif not self.scl and scl:
            self.rise(sda)
        elif self.scl and not scl:
            self.fall()
        self.sda, self.scl = sda, scl

    def rise(self, sda):
        if self.state in ("control", "address", "data"):
            self.shift = (self.shift << 1 | (1 if sda else 0)) & 0xFF
            self.bits += 1
        elif self.state == "ack-out":
            pass
        elif self.state == "send":
            self.bits += 1
        elif self.state == "ack-in":
            self.more = not sda      # the master pulls low for "more"

    def fall(self):
        if self.state in ("control", "address", "data") and self.bits == 8:
            byte, self.bits = self.shift, 0
            if self.state == "control":
                if byte & 0xFE != self.control:
                    self.state = "idle"
                    return
                self.reading = bool(byte & 1)
                self.after = "send" if self.reading else "address"
            elif self.state == "address":
                self.pointer = byte % len(self.data)
                self.after = "data"
            else:
                self.written.append(byte)
                self.after = "data"
            self.state = "ack-out"
            self.pull = True
        elif self.state == "ack-out":
            self.state = self.after
            self.bits = 0
            self.pull = False
            if self.state == "send":
                self.load()
        elif self.state == "send":
            if self.bits == 8:
                self.state = "ack-in"
                self.pull = False
            else:
                self.load()
        elif self.state == "ack-in":
            if self.more:
                self.pointer = (self.pointer + 1) % len(self.data)
                self.state, self.bits = "send", 0
                self.load()
            else:
                self.state = "idle"
                self.pull = False

    def load(self):
        bit = self.data[self.pointer] >> (7 - self.bits) & 1
        self.pull = not bit


class Port4(object):
    """Port 4 as the ROM's 'w' and 'r' see it, with the EEPROM on bits 6
    and 7."""

    DDR, DR, PCR = 0xFFFFC5, 0xFFFFC7, 0xFFFFDA

    def __init__(self, eeprom):
        self.eeprom = eeprom
        self.ddr = 0xC5              # as the application left it
        self.dr = 0xC4
        self.pcr = 0x00
        self.other_ddr_writes = []

    def write(self, addr, value):
        if addr == self.DDR:
            self.ddr = value
            if value & 0x3F:
                self.other_ddr_writes.append(value)
        elif addr == self.DR:
            self.dr = value
        elif addr == self.PCR:
            self.pcr = value
        else:
            return None
        scl = bool(self.dr & 0x40) if self.ddr & 0x40 else True
        sda = bool(self.dr & 0x80) if self.ddr & 0x80 else True
        if self.eeprom:
            self.eeprom.lines(sda and not self.eeprom.pull, scl)
        # the ROM's read-back: the direction register is write-only
        return False if addr == self.DDR else self.read(addr) == value

    def read(self, addr):
        if addr == self.DDR:
            return 0xFF
        if addr == self.PCR:
            return self.pcr
        if addr == self.DR:
            v = self.dr & self.ddr
            if not self.ddr & 0x80:
                pulled = self.eeprom.pull if self.eeprom else False
                v |= 0 if pulled else 0x80
            if not self.ddr & 0x20:
                v |= 0x20            # the pedal line, an input
            return v
        return None


class Rom(object):
    """One boot ROM's serial service: a byte in, what it sends back out."""

    def __init__(self, mem, has_raw=True):
        self.mem = mem
        self.has_raw = has_raw
        self.state = None
        self.on_trme = self.on_confirm = self.on_baud = self.on_reset = None
        self.cut_page_at = None      # truncate one 'N' reply at this address
        self.has_halt = True
        self.on_halt = None
        self.port4 = None

    def peek(self, addr):
        addr &= 0xFFFFFF
        if self.port4 is not None:
            v = self.port4.read(addr)
            if v is not None:
                return v
        return self.mem[addr]

    def byte(self, c):
        ch = bytes([c])
        if self.state is None:
            return self.idle(ch)
        kind = self.state[0]
        if kind == "hex":
            _, letter, want, got = self.state
            if ch in b"0123456789ABCDEF":
                got += ch
                if len(got) < want:
                    self.state = ("hex", letter, want, got)
                    return ch
                self.state = None
                return ch + self.finish(letter, got)
            self.state = None
            return b"?"
        if kind == "trme":
            want = b"rME"[self.state[1]:self.state[1] + 1]
            if ch != want:
                self.state = None
                return b"N"
            if self.state[1] == 2:
                self.state = None
                if self.on_trme:
                    self.on_trme()
            else:
                self.state = ("trme", self.state[1] + 1)
            return ch
        if kind == "confirm":
            self.state = None
            if ch != b"Q":
                return b"N"
            return b"Q" + ((self.on_confirm() or b"") if self.on_confirm else b"")
        raise AssertionError(kind)

    def idle(self, ch):
        if ch in b"RrL" or (ch == b"N" and self.has_raw):
            self.state = ("hex", ch, 12 if ch == b"L" else 6, b"")
            return ch
        if ch == b"J":
            self.state = ("hex", ch, 2, b"")
            return ch
        if ch == b"w":
            self.state = ("hex", ch, 8, b"")
            return ch
        if ch == b"H" and self.has_halt:
            if self.on_halt:
                self.on_halt()
            return ch
        if ch == b"T":
            self.state = ("trme", 0)
            return ch
        if ch == b"Y":
            self.state = ("confirm",)
            return ch
        if ch == b"V":
            return b"V0C"
        if ch == b"I":
            return b"IBERNINA Electronic AG\rBiosVersion: 1.20\rJuly 97\r"
        if ch == b"K":
            return b"O"
        if ch == b"X":
            if self.on_reset:
                self.on_reset()
            return b"X"
        return b"Q"

    def finish(self, letter, digits):
        if letter == b"J":
            if self.on_baud:
                self.on_baud(int(digits, 16))
            return b""
        addr = int(digits[:6], 16)
        if letter == b"w":
            ok = self.port4.write(addr, int(digits[6:], 16)) \
                if self.port4 is not None else None
            return b"O" if ok else b"N"
        if letter == b"r":
            return b"%02XO" % self.peek(addr)
        if letter == b"R":
            return b"".join(b"%02X" % self.mem[addr + i]
                            for i in range(32)) + b"O"
        if letter == b"N":
            data = bytes(self.mem[addr + i] for i in range(256)) + b"O"
            if self.cut_page_at == addr:
                self.cut_page_at = None
                return data[:200]
            return data
        if letter == b"L":
            n = int(digits[6:], 16)
            return b"%08XO" % (sum(self.mem[addr + i] for i in range(n))
                               & 0xFFFFFFFF)
        raise AssertionError(letter)


class Machine(object):
    """The sewing machine, and what hangs off it."""

    def __init__(self, rate=19200, module=True, card=True, powered=True,
                 has_raw=True, confirm_bridges=True, bridged=False,
                 eeprom=0x50, has_halt=True, eeprom_size=256):
        self.master, self.slave = pty.openpty()
        self.port = os.ttyname(self.slave)
        self.rate = rate
        self.module = module
        self.confirm_bridges = confirm_bridges
        self.bridged = bridged
        self.sewing_mem = Memory(1, {
            0x57FF80: b"\xB4\xA5",
            0x200100: b"NMMV01.00\x00English     \x00Bernina E",
            0xFFFED9: b"\x00"})
        self.module_mem = Memory(2, {
            0x57FF80: b"\xFF\xFF",
            0x200100: b"SRMV01.00 \x00Fritz Gegauf AG\r\x00Oct ",
            0xFFFED9: b"\x83" if card else b"\x82"})
        self.sewing = Rom(self.sewing_mem, has_raw)
        self.modrom = Rom(self.module_mem, has_raw)
        self.sewing.on_confirm = self._confirm
        self.sewing.on_baud = self._baud
        self.sewing.on_reset = self._reset
        self.modrom.on_trme = self._end_bridge
        self.eeprom = Eeprom(eeprom, eeprom_size) if eeprom else None
        self.rate_changes = 0
        self.port4 = Port4(self.eeprom)
        self.sewing.port4 = self.port4
        self.sewing.has_halt = has_halt
        self.sewing.on_halt = self._halt
        self.halted = False
        self.port_writes_while_running = 0
        inner = self.port4.write

        def guarded(addr, value):
            if self.mode == "app" and not self.halted:
                self.port_writes_while_running += 1
            return inner(addr, value)
        self.port4.write = guarded
        self.mode = "app" if powered else "off"
        self.handshake = None        # (matched, then, deadline, drain)
        self.pending = []            # (time, action)
        self.log = bytearray()
        self.wrong_rate = 0
        self.resets = 0
        self.stop = False
        self.thread = threading.Thread(target=self._loop, daemon=True)
        self.thread.start()

    # -- the model --

    def host_rate(self):
        return SPEED.get(termios.tcgetattr(self.slave)[5])

    def _send(self, data):
        if data:
            os.write(self.master, data)

    def _later(self, delay, action):
        self.pending.append((time.monotonic() + delay, action))

    def _confirm(self):
        if not self.module:
            return b""
        if self.confirm_bridges:
            self.bridged = True
        return b"O"

    def _end_bridge(self):
        self.bridged = False

    def _baud(self, brr):
        self.rate_changes += 1
        self.rate = BRR_RATE[brr]
        self._later(0.08, lambda: self._announce(None, 3.0, False))

    def _halt(self):
        self.halted = True

    def _reset(self):
        self.resets += 1
        self.halted = False
        self.rate = 19200
        self.mode = "rom"
        self._later(0.05, lambda: self._announce("boot", 0.6, False))

    def power_on(self, drain=True):
        self.rate = 19200
        self.mode = "rom"
        self._announce("boot", 0.6, drain)

    def _announce(self, then, window, drain):
        self._send(b"BOS")
        self.handshake = [0, then, time.monotonic() + window, drain]

    def _handshake_byte(self, c):
        h = self.handshake
        if h[3]:                     # one waiting byte is thrown away
            h[3] = False
            return
        if c == b"EB"[h[0]]:
            self._send(bytes([c]))
            h[0] += 1
            if h[0] == 2:
                self.handshake = None
                if h[1] == "boot":
                    self._send(b"M")
        else:
            self._send(b"Q")
            h[0] = 0

    def _byte(self, c):
        self.log.append(c)
        if self.mode == "off":
            return
        if self.host_rate() != self.rate:
            self.wrong_rate += 1     # noise, as far as the receiver knows
            return
        if self.handshake is not None:
            self._handshake_byte(c)
        elif self.bridged:
            self._send(self.modrom.byte(c))
        else:
            self._send(self.sewing.byte(c))

    def _loop(self):
        while not self.stop:
            now = time.monotonic()
            due = [p for p in self.pending if p[0] <= now]
            self.pending = [p for p in self.pending if p[0] > now]
            for _, action in due:
                action()
            h = self.handshake
            if h is not None and now > h[2]:
                self.handshake = None
                if h[1] == "boot":   # nobody claimed it: the application
                    self._send(b"N")
                    self.mode = "app"
                else:                # a rate nobody followed: back to 19200
                    self.rate = 19200
                    self._announce(None, 3.0, False)
            r, _, _ = select.select([self.master], [], [], 0.01)
            if r:
                try:
                    data = os.read(self.master, 4096)
                except OSError:
                    continue
                for c in data:
                    self._byte(c)

    def close(self):
        self.stop = True
        self.thread.join(2)
        os.close(self.master)
        os.close(self.slave)


def run_tool(machine, *args, **kw):
    cmd = [sys.executable, TOOL, "-p", machine.port] + list(args)
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          timeout=kw.get("timeout", 120))


class Download(unittest.TestCase):
    def setUp(self):
        self.machines = []
        self.dir = tempfile.mkdtemp()
        self.out = os.path.join(self.dir, "image.bin")

    def tearDown(self):
        for m in self.machines:
            m.close()

    def machine(self, **kw):
        m = Machine(**kw)
        self.machines.append(m)
        return m

    def ok(self, r):
        self.assertEqual(r.returncode, 0, r.stderr.decode())

    def image(self):
        with open(self.out, "rb") as f:
            return f.read()

    def test_sewing_machine(self):
        m = self.machine(module=False)
        r = run_tool(m, "-o", self.out, "--start", "200000", "--end", "200800")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0x200000, 0x200800))
        self.assertEqual(m.rate, 57600)
        self.assertIn(b"NMMV01.00", r.stderr)
        self.assertIn(b"BiosVersion: 1.20", r.stderr)

    def test_long_port_option_and_stdout(self):
        m = self.machine(module=False)
        r = subprocess.run([sys.executable, TOOL, "--port=" + m.port,
                            "--start", "000000", "--end", "000300", "-q"],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           timeout=60)
        self.ok(r)
        self.assertEqual(r.stdout, m.sewing_mem.span(0, 0x300))
        self.assertEqual(r.stderr, b"")

    def test_found_at_the_rate_it_was_left_at(self):
        m = self.machine(module=False, rate=57600)
        r = run_tool(m, "-o", self.out, "--start", "0", "--end", "200")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0, 0x200))
        self.assertNotIn(b"J", bytes(m.log))        # no rate change asked for

    def test_unaligned_range(self):
        m = self.machine(module=False)
        r = run_tool(m, "-o", self.out, "--start", "200010", "--end", "200155")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0x200010, 0x200155))

    def test_stays_at_19200_when_asked(self):
        m = self.machine(module=False)
        r = run_tool(m, "-o", self.out, "-b", "19200", "--end", "100")
        self.ok(r)
        self.assertEqual(m.rate, 19200)
        self.assertEqual(self.image(), m.sewing_mem.span(0, 0x100))

    def test_embroidery_module(self):
        m = self.machine()
        r = run_tool(m, "-e", "-o", self.out, "--start", "200000",
                     "--end", "200400")
        self.ok(r)
        self.assertEqual(self.image(), m.module_mem.span(0x200000, 0x200400))
        self.assertFalse(m.bridged, "the session was left open")
        self.assertIn(b"SRMV01.00", r.stderr)

    def test_embroidery_module_when_the_rate_change_does_not_bridge(self):
        m = self.machine(confirm_bridges=False)
        r = run_tool(m, "-e", "-o", self.out, "--end", "100")
        # The 'O' comes but nothing is joined, so the sewing machine is still
        # the one answering -- which has to be noticed, not dumped.
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"still the one answering", r.stderr)

    def test_no_module_attached(self):
        m = self.machine(module=False)
        r = run_tool(m, "-e", "-o", self.out, "--end", "100")
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"is the module attached", r.stderr)

    def test_session_left_open_is_used(self):
        m = self.machine(rate=57600, bridged=True)
        r = run_tool(m, "-e", "-o", self.out, "--end", "200")
        self.ok(r)
        self.assertEqual(self.image(), m.module_mem.span(0, 0x200))
        self.assertFalse(m.bridged, "the session was left open")

    def test_session_left_open_is_closed_for_the_sewing_machine(self):
        m = self.machine(rate=57600, bridged=True)
        r = run_tool(m, "-o", self.out, "--end", "200")
        self.ok(r)
        self.assertFalse(m.bridged)
        self.assertEqual(self.image(), m.sewing_mem.span(0, 0x200))

    def test_pc_card(self):
        m = self.machine()
        r = run_tool(m, "-c", "-o", self.out, "--end", "C00300")
        self.ok(r)
        self.assertEqual(self.image(), m.module_mem.span(0xC00000, 0xC00300))
        self.assertFalse(m.bridged)

    def test_pc_card_default_range_is_the_card_window(self):
        m = self.machine()
        r = run_tool(m, "-c", "-o", self.out, "--start", "DFFE00")
        self.ok(r)
        self.assertEqual(self.image(), m.module_mem.span(0xDFFE00, 0xE00000))

    def test_no_card(self):
        m = self.machine(card=False)
        r = run_tool(m, "-c", "-o", self.out, "--end", "C00100")
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"reports no card", r.stderr)
        self.assertFalse(m.bridged, "the session was left open")
        r = run_tool(m, "-c", "--force", "-o", self.out, "--end", "C00100")
        self.ok(r)
        self.assertEqual(self.image(), m.module_mem.span(0xC00000, 0xC00100))

    def test_caught_at_reset(self):
        m = self.machine(powered=False, module=False)
        # after the tool has given up looking for a running machine and
        # asked for it to be switched on
        threading.Timer(4.0, m.power_on).start()
        r = run_tool(m, "-o", self.out, "--start", "0", "--end", "400",
                     "--wait", "20")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0, 0x400))
        self.assertIn(b"Switch the machine off and on", r.stderr)
        self.assertEqual(m.resets, 1, "the machine was not restarted")
        self.assertNotIn(b"YQ", bytes(m.log))

    def test_module_cannot_be_reached_from_the_boot_rom(self):
        m = self.machine(powered=False)
        r = run_tool(m, "-e", "-o", self.out, "--end", "100", "--wait", "2")
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"running application", r.stderr)

    def test_no_machine_at_all(self):
        m = self.machine(powered=False)
        r = run_tool(m, "-o", self.out, "--end", "100", "--wait", "2")
        self.assertEqual(r.returncode, 1)
        self.assertIn(b'no "BOS"', r.stderr)

    def test_rom_without_the_raw_read(self):
        m = self.machine(module=False, has_raw=False)
        r = run_tool(m, "-o", self.out, "--start", "200000", "--end", "200340")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0x200000, 0x200340))
        self.assertIn(b"reading in hex", r.stderr)

    def test_page_cut_short_is_read_again(self):
        m = self.machine(module=False)
        m.sewing.cut_page_at = 0x200200
        r = run_tool(m, "-o", self.out, "--start", "200000", "--end", "200400")
        self.ok(r)
        self.assertEqual(self.image(), m.sewing_mem.span(0x200000, 0x200400))
        self.assertIn(b"attempt 1 of", r.stderr)

    def test_verify(self):
        m = self.machine(module=False)
        r = run_tool(m, "-o", self.out, "--start", "1F000", "--end", "21000",
                     "--verify")
        self.ok(r)
        self.assertIn(b"checks against the machine", r.stderr)
        self.assertEqual(self.image(), m.sewing_mem.span(0x1F000, 0x21000))

    # ---- -f: the flash devices ----

    def flash_of(self, mem, regions):
        return b"".join(mem.span(lo, hi) for lo, hi in regions)

    SEWING = ((0x000000, 0x008000), (0x200000, 0x400000),
              (0x500000, 0x600000))
    MODULE = ((0x000000, 0x004000), (0x200000, 0x400000))

    def test_flash_only(self):
        m = self.machine(module=False)
        r = run_tool(m, "-f", "-o", self.out, timeout=900)
        self.ok(r)
        self.assertEqual(self.image(),
                         self.flash_of(m.sewing_mem, self.SEWING))
        # the flash and nothing else: the machine is never stopped and the
        # EEPROM's port is never touched
        self.assertFalse(m.halted)
        self.assertEqual(m.resets, 0)
        self.assertEqual(m.eeprom.starts, 0)
        self.assertEqual(m.port_writes_while_running, 0)

    def test_flash_only_to_stdout(self):
        m = self.machine(module=False)
        r = subprocess.run([sys.executable, TOOL, "-p", m.port,
                            "--flashonly", "-q"], stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=900)
        self.ok(r)
        self.assertEqual(r.stdout, self.flash_of(m.sewing_mem, self.SEWING))

    def test_flash_only_embroidery_module(self):
        m = self.machine()
        r = run_tool(m, "-e", "-f", "-o", self.out, timeout=900)
        self.ok(r)
        self.assertEqual(self.image(),
                         self.flash_of(m.module_mem, self.MODULE))
        self.assertFalse(m.halted)
        self.assertEqual(m.eeprom.starts, 0)
        self.assertFalse(m.bridged)

    def test_flash_only_caught_at_reset(self):
        m = self.machine(powered=False, module=False)
        threading.Timer(4.0, m.power_on).start()
        r = run_tool(m, "-f", "-o", self.out, "--wait", "20", timeout=900)
        self.ok(r)
        self.assertEqual(self.image(),
                         self.flash_of(m.sewing_mem, self.SEWING))
        self.assertEqual(m.eeprom.starts, 0)
        self.assertEqual(m.resets, 1)

    # ---- --eeprom: the serial part on port 4, by itself ----

    def json_bytes(self, path):
        import json
        with open(path) as f:
            j = json.load(f)
        self.assertEqual(j["size"], 256)
        return j, bytes(int(x, 16) for row in j["rows"]
                        for x in row.split(":")[1].split())

    def test_eeprom(self):
        m = self.machine(module=False)
        js = os.path.join(self.dir, "eeprom.json")
        r = run_tool(m, "--eeprom", "-o", self.out, "--eeprom-json", js,
                     timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), m.eeprom.data)
        # the port was only touched with the application stopped, the other
        # six pins were inputs throughout, nothing was written to the part,
        # and the machine was started again
        self.assertEqual(m.port_writes_while_running, 0)
        self.assertEqual(m.port4.other_ddr_writes, [])
        self.assertEqual(m.eeprom.written, [])
        self.assertEqual(m.resets, 1)
        # the data bits of the pins that had been outputs are as they were
        # (an input's bit takes the pin's level, as it does every time the
        # firmware's own read-modify-write touches the port)
        self.assertEqual(m.port4.dr & 0x05, 0x04, "the other pins' data")
        # the link is not moved to another rate for it
        self.assertEqual(m.rate_changes, 0)
        _, got = self.json_bytes(js)
        self.assertEqual(got, m.eeprom.data)

    def test_eeprom_to_stdout(self):
        m = self.machine(module=False)
        r = subprocess.run([sys.executable, TOOL, "-p", m.port, "--eeprom",
                            "--eeprom-size", "16", "-q"],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           timeout=900)
        self.ok(r)
        self.assertEqual(r.stdout, m.eeprom.data[:16])

    def test_eeprom_with_the_module_attached(self):
        m = self.machine()
        r = run_tool(m, "--eeprom", "--eeprom-size", "8", "-o", self.out,
                     timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), m.eeprom.data[:8])
        self.assertFalse(m.bridged)
        self.assertEqual(m.resets, 1)

    def test_eeprom_caught_at_reset(self):
        m = self.machine(powered=False, module=False)
        threading.Timer(4.0, m.power_on).start()
        r = run_tool(m, "--eeprom", "--eeprom-size", "16", "-o", self.out,
                     "--wait", "20", timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), m.eeprom.data[:16])
        self.assertFalse(m.halted, "no halt is needed in the boot ROM")
        self.assertEqual(m.resets, 1)

    def test_eeprom_that_answers_the_standard_control_byte(self):
        m = self.machine(module=False, eeprom=0xA0)
        r = run_tool(m, "--eeprom", "--eeprom-size", "16", "-o", self.out,
                     timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), m.eeprom.data[:16])
        self.assertIn(b"control byte H'A0", r.stderr)

    def test_two_register_part(self):
        # What a real 1.47 machine has there: two registers read in turn,
        # whatever is asked for. The file is what came back; the JSON has
        # the pair where the firmware addresses it.
        m = self.machine(module=False, eeprom_size=2)
        pair = m.eeprom.data
        js = os.path.join(self.dir, "eeprom.json")
        r = run_tool(m, "--eeprom", "--eeprom-size", "32", "-o", self.out,
                     "--eeprom-json", js, timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), pair * 16)
        self.assertIn(b"two-register part", r.stderr)
        self.assertIn(b"--eeprom-size 2", r.stderr)
        j, got = self.json_bytes(js)
        expected = bytearray(b"\xFF" * 256)
        expected[0xA9], expected[0xAA] = pair
        self.assertEqual(got, bytes(expected))
        self.assertIn("two-register", j["note"])

    def test_two_register_part_read_as_two_bytes(self):
        m = self.machine(module=False, eeprom_size=2)
        js = os.path.join(self.dir, "eeprom.json")
        r = run_tool(m, "--eeprom", "--eeprom-size", "2", "-o", self.out,
                     "--eeprom-json", js, timeout=900)
        self.ok(r)
        self.assertEqual(self.image(), m.eeprom.data)
        _, got = self.json_bytes(js)
        self.assertEqual((got[0xA9], got[0xAA]), tuple(m.eeprom.data))
        self.assertEqual(got.count(0xFF), 254)

    def test_no_eeprom_answers(self):
        m = self.machine(module=False, eeprom=None)
        r = run_tool(m, "--eeprom", "-o", self.out, timeout=900)
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"no EEPROM acknowledged", r.stderr)
        self.assertEqual(self.image(), b"")
        self.assertEqual(m.resets, 1, "halted and not restarted")

    def test_rom_without_halt(self):
        m = self.machine(module=False, has_halt=False)
        r = run_tool(m, "--eeprom", "-o", self.out, timeout=900)
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"has no halt", r.stderr)
        self.assertEqual(m.port_writes_while_running, 0)

    def test_eeprom_is_a_download_of_its_own(self):
        m = self.machine(module=False)
        for extra in (["--eeprom", "-f"], ["--eeprom", "-e"],
                      ["--eeprom", "--start", "0"],
                      ["--eeprom-json", "x.json"], ["--eeprom-size", "2"],
                      ["-f", "--no-eeprom"],
                      ["--eeprom", "--eeprom-size", "0"],
                      ["--eeprom", "--eeprom-size", "257"]):
            r = run_tool(m, "-o", self.out, *extra)
            self.assertEqual(r.returncode, 2, " ".join(extra))
        self.assertEqual(m.eeprom.starts, 0)

    def test_flash_only_takes_no_range(self):
        m = self.machine(module=False)
        r = run_tool(m, "-f", "--start", "0", "-o", self.out)
        self.assertEqual(r.returncode, 2)

    def test_refuses_a_terminal(self):
        m = self.machine(module=False)
        master, slave = pty.openpty()
        try:
            r = subprocess.run([sys.executable, TOOL, "-p", m.port,
                                "--end", "100"], stdout=slave,
                               stderr=subprocess.PIPE, timeout=30)
        finally:
            os.close(master)
            os.close(slave)
        self.assertEqual(r.returncode, 1)
        self.assertIn(b"stdout is a terminal", r.stderr)


if __name__ == "__main__":
    unittest.main()
