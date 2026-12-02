#!/usr/bin/env python3
"""Tests for bernina180flashtool, against a machine that is not there.

There is no artista on the bench here, so the far end is built: host/
test_artista180download.py already models the boot ROM's serial service on a
pty -- memory, the "BOS"/"EB" window at reset, the rate change and its
fail-safe, and the bridge to the embroidery module. This adds the one command
the download tool never sends, 'M', which is what a burn is made of, and
drives the tool as a subprocess over the pty exactly as it would drive a
machine.

What this does not prove is how the real part behaves: a page programming
cycle takes real time on flash and none here, and the ROM's own behaviour is
modelled from the sequences in host/, not observed. The protocol handling,
the region arithmetic and every refusal are what is covered.

    python3 bernina_artista180/test_bernina180flashtool.py
"""

import importlib.util
import os
import select
import subprocess
import sys
import tempfile
import threading
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TOOL = os.path.join(HERE, "bernina180flashtool")

sys.path.insert(0, os.path.join(ROOT, "host"))
import test_artista180download as harness        # noqa: E402

SPACE_END = 0x1000000
APP_FIRST, APP_END = 0x200000, 0x400000
DATA_FIRST, DATA_END = 0x500000, 0x600000


# ---- the missing command ----------------------------------------------------

class FlashRom(harness.Rom):
    """The boot ROM, plus 'M': stream into flash, two hex digits a byte.

    The real ROM buffers the page under the cursor and programs it when the
    address crosses into the next one; nothing of that is visible from the
    wire, so this just stores each byte as it completes. Any non-hex character
    ends the stream, and the ROM answers '?' to it rather than echoing it.

    The flash command interface is modelled too, because the ROM uses it to
    decide whether it will stream at all. [devices] maps a bank to the
    manufacturer and device bytes the array answers with in autoselect mode;
    'M' refuses a bank that is not the Atmel H'1F/H'A4 part and answers 'V'
    once the address is in, which is what a real 180 did. A bank in
    [ram_banks] takes the command bytes as data instead, like memory.
    """

    def __init__(self, *args, **kw):
        super().__init__(*args, **kw)
        self.streamed = bytearray()
        self.stream_base = None
        self.drop_at = None          # an address to quietly not store
        self.devices = {0x20: (0x1F, 0xA4), 0x50: (0x1F, 0xA4)}
        # The H8/3003's own 4K of RAM is at the top of bank H'FF, which is
        # where the staged loader goes.
        self.ram_banks = {0xFF}
        self.autoselect = set()
        self.unlock = {}
        self.pages = bytearray()     # what a 'PB' download delivered
        self.page_base = None
        self.fail_page_at = None     # a page whose status comes back 'V'
        self.raw_window = False      # taking the 256 bytes of a page
        self.m_refuses = False       # 'M' says 'V' whatever the device is
        self.records = []            # (address, page) the loader was given
        self.loader_runs = True      # whether a jump to it goes anywhere

    # ---- the staged loader

    def go(self):
        """'G': jump to the longword at H'200004.

        What a real machine does next depends entirely on what is there, and
        the only part of that this can model is whether the bytes at the
        address are the loader bernina180flashtool carries. If they are, it
        speaks the loader's protocol. If they are not, nothing comes back --
        which is what a jump into the wrong place looks like from the host.
        """
        where = 0
        for i in range(4):
            where = (where << 8) | self.mem[(0x200004 + i) & 0xFFFFFF]
        where &= 0xFFFFFF
        want = flashtool.LOADER
        got = bytes(self.mem[(where + i) & 0xFFFFFF]
                    for i in range(len(want)))
        if not self.loader_runs or got != want:
            self.state = None
            return b""
        self.state = ("lwait",)
        return b"O" + b"E"

    def write_block(self, addr, page):
        """flash_write_block at H'000ADC, which asks the device nothing.

        It loads the page into the RAM buffer, copies the block over it and
        programs it back. No identify, no unlock sequence, no command byte:
        this is the entry point the application's own settings go through,
        and it is why a bank that answers no autoselect can be written at
        all.
        """
        for i, value in enumerate(page):
            if addr + i == self.drop_at:
                continue            # a byte that quietly does not program
            self.mem.fixed[(addr + i) & 0xFFFFFF] = value

    def pb_takes(self, mfr, dev):
        """Whether 'PB' has a programmer for this device.

        Written from the ROM's own tests rather than from the tool's table,
        so that the two disagreeing shows up as a failure here: the Atmel
        H'1F/H'A4 gets the page programmer, and the H'AD and H'D5 devices of
        the three manufacturers it tests get the byte-at-a-time one.
        """
        if mfr not in (0x01, 0x04, 0x1F):
            return False
        if mfr == 0x1F and dev == 0xA4:
            return True
        return dev in (0xAD, 0xD5)

    # ---- the array's command interface

    def flash_write(self, bank, addr, value):
        """One write seen by the device. True if it was stored as data."""
        off = addr & 0xFFFF
        step = self.unlock.get(bank, 0)
        if off == 0x5555 and value == 0xAA and step == 0:
            self.unlock[bank] = 1
            return False
        if off == 0x2AAA and value == 0x55 and step == 1:
            self.unlock[bank] = 2
            return False
        if off == 0x5555 and step == 2:
            self.unlock[bank] = 0
            if value == 0x90:
                self.autoselect.add(bank)
            elif value == 0xF0:
                self.autoselect.discard(bank)
            return False
        # Out of sequence: a bare write to a protected array does nothing.
        self.unlock[bank] = 0
        return False

    def peek(self, addr):
        bank = (addr >> 16) & 0xFF
        if bank in self.autoselect and (addr & 0xFFFF) in (0, 1):
            return self.devices[bank][addr & 1]
        return super().peek(addr)

    def finish(self, letter, digits):
        if letter == b"w":
            addr = int(digits[:6], 16)
            value = int(digits[6:], 16)
            bank = (addr >> 16) & 0xFF
            if bank in self.ram_banks:
                self.mem.fixed[addr & 0xFFFFFF] = value
                return b"O"
            if bank in self.devices:
                return b"O" if self.flash_write(bank, addr, value) else b"N"
        return super().finish(letter, digits)

    def idle(self, ch):
        if ch == b"G":
            return ch + self.go()
        if ch == b"M":
            self.state = ("maddr", b"")
            return ch
        if ch == b"P":
            self.state = ("pkind",)
            return ch
        return super().idle(ch)

    def byte(self, c):
        ch = bytes([c])
        if self.state is not None and self.state[0] == "maddr":
            if ch not in b"0123456789ABCDEF":
                self.state = None
                return b"?"
            digits = self.state[1] + ch
            if len(digits) < 6:
                self.state = ("maddr", digits)
                return ch
            base = int(digits, 16)
            if (self.m_refuses
                    or self.devices.get((base >> 16) & 0xFF) != (0x1F, 0xA4)):
                # The ROM identifies the bank before it takes any data, and
                # this is its answer when the part is not the one its page
                # programmer drives. The echo goes first, then the refusal.
                self.state = None
                return ch + b"V"
            self.stream_base = base
            self.streamed = bytearray()
            self.state = ("mdata", self.stream_base, b"")
            return ch
        if self.state is not None and self.state[0] == "mdata":
            _, addr, half = self.state
            if ch not in b"0123456789ABCDEF":
                self.state = None
                return b"?"
            if not half:
                self.state = ("mdata", addr, ch)
                return ch
            value = int(half + ch, 16)
            if addr != self.drop_at:
                self.mem.fixed[addr & 0xFFFFFF] = value
            self.streamed.append(value)
            self.state = ("mdata", addr + 1, b"")
            return ch
        if self.state is not None and self.state[0] == "lwait":
            if ch != b"Y":
                # The loader returns, and the return lands back in the
                # service routine, which comes round to idle.
                self.state = None
                return b"O"
            self.state = ("laddr", b"")
            self.raw_window = True
            return b"Y"
        if self.state is not None and self.state[0] == "laddr":
            digits = self.state[1] + ch
            if len(digits) < 3:
                self.state = ("laddr", digits)
                return b""
            self.state = ("ldata", int.from_bytes(digits, "big"), bytearray())
            return b""
        if self.state is not None and self.state[0] == "ldata":
            _, addr, buf = self.state
            buf.append(c)
            if len(buf) < 256:
                self.state = ("ldata", addr, buf)
                return b""
            self.raw_window = False
            self.write_block(addr, buf)
            self.records.append((addr, bytes(buf)))
            # Then it reads the page back out of the flash and compares.
            back = bytes(self.mem[(addr + i) & 0xFFFFFF] for i in range(256))
            if back != bytes(buf):
                self.state = None
                return b"N"
            self.state = ("lwait",)
            return b"O" + b"E"
        if self.state is not None and self.state[0] == "pkind":
            if ch == b"B":
                self.state = ("pbank", b"")
                return b"B"
            # 'PS', a single sector, is not modelled: nothing sends it.
            self.state = None
            return b"N"
        if self.state is not None and self.state[0] == "pbank":
            if ch not in b"0123456789ABCDEF":
                self.state = None
                return b"?"
            digits = self.state[1] + ch
            if len(digits) < 2:
                self.state = ("pbank", digits)
                return ch
            bank = int(digits, 16)
            mfr, dev = self.devices.get(bank, (None, None))
            if mfr is None or not self.pb_takes(mfr, dev):
                self.state = None
                return ch + b"V"
            self.page_base = bank << 16
            self.pages = bytearray()
            self.state = ("pwait", self.page_base)
            # Ready, and the first page asked for in the same breath.
            return ch + b"O" + b"E"
        if self.state is not None and self.state[0] == "pwait":
            addr = self.state[1]
            if ch != b"Y":
                self.state = None       # anything but 'Y' ends the download
                return b"N"
            self.state = ("pdata", addr, bytearray())
            self.raw_window = True
            return b"Y"
        if self.state is not None and self.state[0] == "pdata":
            _, addr, buf = self.state
            buf.append(c)
            if len(buf) < 256:
                self.state = ("pdata", addr, buf)
                return b""              # raw bytes are not echoed
            self.raw_window = False
            for i, value in enumerate(buf):
                if addr + i == self.drop_at:
                    continue        # a byte that quietly does not program
                self.mem.fixed[(addr + i) & 0xFFFFFF] = value
            self.pages.extend(buf)
            status = b"V" if addr == self.fail_page_at else b"O"
            self.state = ("pwait", addr + 256)
            return status + b"E"
        return super().byte(c)


harness.Rom = FlashRom


class StrictMachine(harness.Machine):
    """The machine, with the one-character receive register modelled.

    The SCI holds one character. A host that writes a second before the
    first has been echoed overruns it, and the machine answers '!', a line
    error -- which is why every character of every operand waits on its echo.

    Measured on a real 180: "RF?" written in one go gets '!' every time, and
    the same three characters sent one at a time get "RF?" every time. The
    fake echoed anything it was given, so a probe that wrote the three
    together passed here and found nothing on the bench.

    This is harness.Machine._loop with the chunk length checked. A chunk of
    more than one byte can only mean the host ran ahead of the echo.
    """

    def __init__(self, *args, **kw):
        self.overruns = 0
        super().__init__(*args, **kw)

    def _loop(self):
        while not self.stop:
            now = time.monotonic()
            due = [q for q in self.pending if q[0] <= now]
            self.pending = [q for q in self.pending if q[0] > now]
            for _, action in due:
                action()
            h = self.handshake
            if h is not None and now > h[2]:
                self.handshake = None
                if h[1] == "boot":
                    self._send(b"N")
                    self.mode = "app"
                else:
                    self.rate = 19200
                    self._announce(None, 3.0, False)
            r, _, _ = select.select([self.master], [], [], 0.01)
            if r:
                try:
                    data = os.read(self.master, 4096)
                except OSError:
                    continue
                # A 'PB' page is 256 raw bytes with no echo at all: the
                # one place the host is meant to run on, because the ROM is
                # sitting in a tight receive loop while they arrive.
                raw = (self.sewing.raw_window or self.modrom.raw_window)
                if (len(data) > 1 and not raw and self.mode != "off"
                        and self.host_rate() == self.rate):
                    self.overruns += 1
                    self.log.extend(data)
                    self._send(b"!")        # a line error, and the rest lost
                    continue
                for c in data:
                    self._byte(c)


# ---- the tool, imported for its own small pieces ----------------------------

def load_tool_module():
    spec = importlib.util.spec_from_loader(
        "flashtool",
        importlib.machinery.SourceFileLoader("flashtool", TOOL))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


flashtool = load_tool_module()


# ---- fixtures ---------------------------------------------------------------

def dump_with(app=b"", data=b"", app_blank=False, data_blank=False):
    """A full 16 MiB image with those bytes at the head of each region."""
    image = bytearray(b"\x00" * SPACE_END)
    image[APP_FIRST:APP_END] = b"\xFF" * (APP_END - APP_FIRST)
    image[DATA_FIRST:DATA_END] = b"\xFF" * (DATA_END - DATA_FIRST)
    if not app_blank:
        image[APP_FIRST:APP_FIRST + len(app)] = app
    if not data_blank:
        image[DATA_FIRST:DATA_FIRST + len(data)] = data
    return bytes(image)


def body(tag, length):
    return bytes(((i * 7 + tag * 31) & 0xFF) for i in range(length))


class Base(unittest.TestCase):
    def setUp(self):
        self.machines = []
        self.dir = tempfile.mkdtemp()

    def tearDown(self):
        for m in self.machines:
            m.close()

    def machine(self, **kw):
        m = StrictMachine(**kw)
        self.machines.append(m)
        return m

    def run_tool(self, machine, *args, **kw):
        cmd = [sys.executable, TOOL]
        if machine is not None:
            cmd += ["-p", machine.port]
        cmd += [str(a) for a in args]
        env = dict(os.environ)
        env["HOME"] = kw.get("home", self.dir)
        return subprocess.run(cmd, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, env=env,
                              timeout=kw.get("timeout", 180))

    def ok(self, r):
        self.assertEqual(r.returncode, 0,
                         "exit %d\n%s" % (r.returncode, r.stderr.decode()))
        return r.stdout.decode()

    def fails(self, r):
        self.assertNotEqual(r.returncode, 0, "it should not have succeeded")
        return r.stderr.decode()

    def path(self, name):
        return os.path.join(self.dir, name)

    def write_dump(self, name, image):
        p = self.path(name)
        with open(p, "wb") as f:
            f.write(image)
        return p


# ---- the pieces that need no machine ----------------------------------------

class Pieces(Base):
    def test_sum_is_a_plain_byte_sum(self):
        self.assertEqual(flashtool.local_sum(b"\x01\x02\xFF"), 0x102)

    def test_identity_block_is_split_on_nuls(self):
        raw = b"NMMV02.08\x00English    \x00Bernina Electronic AG  \x00July 98"
        version, fields = flashtool.parse_identity(raw)
        self.assertEqual(version, "NMMV02.08")
        self.assertEqual(fields[1], "English")
        self.assertIn("Bernina Electronic AG", fields)

    def test_identity_without_a_version_says_so(self):
        version, fields = flashtool.parse_identity(b"\xFF" * 32)
        self.assertIsNone(version)
        self.assertEqual(fields, [])

    def test_a_dump_of_the_wrong_size_is_refused(self):
        p = self.write_dump("short.bin", b"\x00" * 1024)
        with self.assertRaises(flashtool.ToolError) as caught:
            flashtool.load_dump(p)
        self.assertIn("full 16 MiB memory dump", str(caught.exception))

    def test_the_region_comes_out_of_the_dump(self):
        app = body(1, 4096)
        image = dump_with(app=app)
        cut = flashtool.cut_region(image, flashtool.APP_REGION, trim=False)
        self.assertEqual(len(cut), APP_END - APP_FIRST)
        self.assertEqual(cut[:4096], app)
        self.assertEqual(set(cut[4096:]), {0xFF})

    def test_trim_stops_after_the_last_byte_that_is_not_ff(self):
        image = dump_with(app=body(1, 300))
        cut = flashtool.cut_region(image, flashtool.APP_REGION, trim=True)
        self.assertEqual(len(cut), 0x200,
                         "trim should round up to a whole page")
        self.assertEqual(cut[:300], image[APP_FIRST:APP_FIRST + 300])

    def test_a_blank_region_is_refused(self):
        image = dump_with(app_blank=True)
        with self.assertRaises(flashtool.ToolError) as caught:
            flashtool.cut_region(image, flashtool.APP_REGION, trim=False)
        self.assertIn("blank", str(caught.exception))

    def test_plain_settings_reader_takes_a_defaultport(self):
        got = flashtool._plain_settings(
            "# a comment\ndefaultport: /dev/cu.usbserial-ABC\n\n")
        self.assertEqual(got, {"defaultport": "/dev/cu.usbserial-ABC"})

    def test_defaultport_comes_from_the_config_file(self):
        with open(self.path("bernina180flashtool.yaml"), "w") as f:
            f.write("defaultport: /dev/cu.nonexistent-port\n")
        r = self.run_tool(None, "probe", home=self.dir)
        self.assertIn("/dev/cu.nonexistent-port", self.fails(r))

    def test_without_a_port_it_says_where_to_put_one(self):
        r = self.run_tool(None, "probe")
        said = self.fails(r)
        self.assertIn("bernina180flashtool.yaml", said)
        self.assertIn("listports", said)

    def test_a_device_that_is_not_a_serial_port_is_named(self):
        said = self.fails(self.run_tool(None, "probe", "-p", "/dev/null"))
        self.assertIn("not a serial port", said)
        self.assertIn("listports", said)

    def test_a_port_that_is_not_there_is_named(self):
        said = self.fails(self.run_tool(None, "probe", "-p",
                                        "/dev/nonexistent-port"))
        self.assertIn("/dev/nonexistent-port", said)

    def test_listports_runs(self):
        r = self.run_tool(None, "listports")
        self.assertIn(r.returncode, (0, 1), r.stderr.decode())

    def test_the_loader_in_the_tool_is_what_its_source_builds(self):
        """The tool carries the loader's bytes because it has to run where
        there is no cross compiler. dataloader/loader.bin is what they came
        from; `make -C dataloader blob` makes new ones."""
        built = os.path.join(HERE, "dataloader", "loader.bin")
        if not os.path.exists(built):
            self.skipTest("dataloader/loader.bin has not been built")
        with open(built, "rb") as f:
            self.assertEqual(flashtool.LOADER, f.read())

    def test_help_describes_every_command(self):
        r = self.run_tool(None, "--help")
        said = self.ok(r)
        for word in ("listports", "probe", "setbaud", "downloadimage",
                     "burnapp", "burndata"):
            self.assertIn(word, said)


# ---- probe ------------------------------------------------------------------

class Probe(Base):
    def test_probe_reports_both_processors_and_the_card(self):
        m = self.machine(module=True, card=True)
        said = self.ok(self.run_tool(m, "probe"))
        self.assertIn("19200 baud", said)
        self.assertIn("NMMV01.00", said)
        self.assertIn("SRMV01.00", said)
        self.assertIn("PC card             present", said)
        self.assertFalse(m.bridged, "the module session should be closed")

    def test_probe_never_runs_ahead_of_an_echo(self):
        m = self.machine()
        self.ok(self.run_tool(m, "probe"))
        self.assertEqual(m.overruns, 0,
                         "every character has to wait on its echo; a block "
                         "write overruns the machine and it answers '!'")

    def test_a_block_write_is_an_overrun(self):
        """Both halves of what the real 180 did, so the model above is not
        wishful: three characters at once get '!', one at a time get "RF?"."""
        m = self.machine()
        port = flashtool.PosixPort(m.port, 19200)
        try:
            port.flush_input()
            port.write(b"RF?")
            self.assertEqual(port.read(8, 1.0), b"!")
            self.assertEqual(m.overruns, 1)
            echoed = b""
            for ch in b"RF?":
                port.write(bytes([ch]))
                echoed += port.read(1, 1.0)
            self.assertEqual(echoed, b"RF?")
            self.assertEqual(m.overruns, 1, "one at a time does not overrun")
        finally:
            port.close()

    def test_probe_says_when_there_is_no_module(self):
        m = self.machine(module=False)
        said = self.ok(self.run_tool(m, "probe"))
        self.assertIn("NMMV01.00", said)
        self.assertIn("embroidery module   none", said)

    def test_probe_says_when_there_is_no_card(self):
        m = self.machine(module=True, card=False)
        said = self.ok(self.run_tool(m, "probe"))
        self.assertIn("PC card             none", said)

    def test_probe_finds_a_machine_left_at_57600(self):
        m = self.machine(rate=57600)
        said = self.ok(self.run_tool(m, "probe"))
        self.assertIn("57600 baud", said)

    def test_probe_reports_no_response_when_nothing_is_on(self):
        m = self.machine(powered=False)
        said = self.fails(self.run_tool(m, "probe"))
        self.assertIn("no response", said)

    def test_usebaud_does_not_scan(self):
        m = self.machine(rate=115200)
        said = self.ok(self.run_tool(m, "probe", "--usebaud=115"))
        self.assertIn("115200 baud", said)

    def test_usebaud_at_the_wrong_rate_says_which_to_run(self):
        m = self.machine(rate=19200)
        said = self.fails(self.run_tool(m, "probe", "--usebaud=115"))
        self.assertIn("probe", said)


# ---- setbaud ----------------------------------------------------------------

class SetBaud(Base):
    def test_setbaud_moves_the_machine(self):
        m = self.machine()
        r = self.run_tool(m, "setbaud", "115")
        self.ok(r)
        self.assertEqual(m.rate, 115200)
        self.assertEqual(m.rate_changes, 1)
        self.assertIn("115200 baud", r.stderr.decode())

    def test_setbaud_57_moves_the_machine(self):
        m = self.machine()
        self.ok(self.run_tool(m, "setbaud", "57"))
        self.assertEqual(m.rate, 57600)

    def test_setbaud_notices_it_is_already_there(self):
        m = self.machine(rate=115200)
        r = self.run_tool(m, "setbaud", "115", "--usebaud=115")
        self.ok(r)
        self.assertIn("already at 115200", r.stderr.decode())
        self.assertEqual(m.rate_changes, 0)

    def test_setbaud_refuses_a_rate_the_machine_has_not_got(self):
        m = self.machine()
        said = self.fails(self.run_tool(m, "setbaud", "38"))
        self.assertIn("invalid choice", said)


# ---- downloadimage ----------------------------------------------------------

class Download(Base):
    def test_downloadimage_writes_the_whole_space(self):
        m = self.machine()
        out = self.path("image.bin")
        self.ok(self.run_tool(m, "downloadimage", out, timeout=900))
        self.assertEqual(os.path.getsize(out), SPACE_END)
        with open(out, "rb") as f:
            f.seek(0x200100)
            self.assertTrue(f.read(9).startswith(b"NMMV01.00"))
            f.seek(0x57FF80)
            self.assertEqual(f.read(2), b"\xB4\xA5")

    def test_downloadimage_recovers_from_a_cut_reply(self):
        m = self.machine()
        m.sewing.cut_page_at = 0x000400
        out = self.path("image.bin")
        self.ok(self.run_tool(m, "downloadimage", out, timeout=900))
        with open(out, "rb") as f:
            f.seek(0x000400)
            self.assertEqual(f.read(256), m.sewing_mem.span(0x400, 0x500))


# ---- burning ----------------------------------------------------------------

class Burn(Base):
    def power_cycle_shortly(self, m, delay=0.8):
        t = threading.Timer(delay, m.power_on)
        t.daemon = True
        t.start()
        return t

    def test_burnapp_sends_the_application_region_a_page_at_a_time(self):
        app = body(1, 0x200)
        path = self.write_dump("source.bin", dump_with(app=app))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("checksum", said)
        self.assertIn("matches", said)
        self.assertEqual(bytes(m.sewing.pages), app)
        self.assertEqual(m.sewing.page_base, APP_FIRST)
        self.assertEqual(len(m.sewing.streamed), 0,
                         "'M' is not the default any more")
        self.assertEqual(m.resets, 1, "it should restart the machine after")

    def test_digits_still_streams_hex_pairs(self):
        app = body(1, 0x200)
        path = self.write_dump("source.bin", dump_with(app=app))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burnapp", path, "--trim", "--yes", "--digits",
                          "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("matches", said)
        self.assertEqual(bytes(m.sewing.streamed), app)
        self.assertEqual(m.sewing.stream_base, APP_FIRST)
        self.assertEqual(len(m.sewing.pages), 0)

    def test_a_page_download_leaves_the_bytes_where_they_belong(self):
        app = body(3, 0x300)
        path = self.write_dump("source.bin", dump_with(app=app))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w",
                              "20"))
        landed = bytes(m.sewing.mem.fixed.get(APP_FIRST + i, 0xFF)
                       for i in range(len(app)))
        self.assertEqual(landed, app)

    def test_burndata_goes_to_the_data_flash(self):
        data = body(2, 0x100)
        path = self.write_dump("source.bin", dump_with(data=data))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burndata", path, "--trim", "--yes",
                              "-w", "20"))
        self.assertEqual(m.sewing.page_base, DATA_FIRST,
                         "data flash is at H'500000, not the application's "
                         "H'200000")
        self.assertEqual(bytes(m.sewing.pages), data)

    def test_burnapp_raises_the_rate_after_the_reset(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-n",
                              "--usebaud=115", "-w", "20"))
        self.assertEqual(m.rate, 115200, "the burn should run at 115200")
        self.assertEqual(m.rate_changes, 1)
        self.assertEqual(len(m.sewing.pages), 0x100)

    def test_burnapp_at_19200_asks_for_no_rate_change(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                              "--usebaud=19", "-w", "20"))
        self.assertEqual(m.rate_changes, 0)
        self.assertEqual(m.rate, 19200)

    def test_a_burn_that_does_not_land_is_not_restarted(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.drop_at = APP_FIRST + 4
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "20"))
        self.assertIn("did not land", said)
        self.assertEqual(m.resets, 0,
                         "a machine with a bad burn must not be restarted")

    def test_no_start_leaves_the_machine_in_the_rom(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-n",
                              "-w", "20"))
        self.assertEqual(m.resets, 0)
        self.assertTrue(m.halted, "the ROM is halted before the stream and "
                                  "nothing has reset it")

    def test_a_machine_never_reset_is_reported_not_burned(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=True)           # on, and never cycled
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "2"))
        self.assertIn("BOS", said)
        self.assertEqual(len(m.sewing.streamed), 0)

    def test_a_blank_region_is_refused_before_the_port_is_touched(self):
        path = self.write_dump("source.bin", dump_with(app_blank=True))
        m = self.machine(powered=False)
        said = self.fails(self.run_tool(m, "burnapp", path, "--yes", "-w", "2"))
        self.assertIn("blank", said)
        self.assertEqual(len(m.sewing.streamed), 0)

    def test_without_yes_and_without_a_terminal_it_refuses(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim",
                                        "-w", "2"))
        self.assertIn("--yes", said)
        self.assertEqual(len(m.sewing.streamed), 0)
    def test_a_part_m_cannot_write_is_taken_by_the_page_path(self):
        """The failure a real 180 gave, and what to do about it.

        'M' has one page programmer and it is for the Atmel H'1F/H'A4; 'PB'
        picks one from the identify code, so a part 'M' refuses outright is
        still a part this can burn.
        """
        app = body(1, 0x200)
        path = self.write_dump("source.bin", dump_with(app=app))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x01, 0xAD)       # an AMD part, not Atmel
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertEqual(bytes(m.sewing.pages), app)
        self.assertIn("H'01 H'AD", said,
                      "it should say what the bank answered")
        self.assertIn("a byte at a time", said)
        self.assertIn("--usebaud=19", said,
                      "this path polls nothing between bytes, so the way out "
                      "of a sum that does not match is a slower link")

    def test_digits_refuses_a_part_it_has_no_programmer_for(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x01, 0xAD)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "--digits", "-w", "20"))
        self.assertIn("one page programmer", said)
        self.assertIn("--digits off", said)
        self.assertEqual(len(m.sewing.streamed), 0)
        self.assertEqual(m.resets, 0)

    def test_a_bank_with_no_write_path_at_all_is_refused(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x90, 0x12)       # nothing the ROM knows
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "20"))
        self.assertIn("no download command", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(m.resets, 0)

    def test_the_atmel_13_part_is_refused_rather_than_used(self):
        """Its only path in this ROM writes every byte to one address."""
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x1F, 0x13)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "20"))
        self.assertIn("cannot ever have worked", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(m.resets, 0)

    def test_a_refusal_the_identify_did_not_predict_is_still_caught(self):
        """The backstop in the stream itself.

        The ROM sends that 'V' on a state pass of its own, so the next
        character out collects it as if it were its own echo -- which is
        what a real 180 did, and it reads like a link fault. Here the
        identify passes and 'M' refuses anyway.
        """
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.m_refuses = True
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "--digits", "-w", "20"))
        self.assertIn("did not identify", said)
        self.assertIn("Nothing was written", said)
        self.assertIn("flashid", said)
        self.assertEqual(len(m.sewing.streamed), 0)
        self.assertEqual(m.resets, 0)

    def test_a_page_that_does_not_program_stops_the_download(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x400)))
        m = self.machine(powered=False)
        m.sewing.fail_page_at = APP_FIRST
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "20"))
        self.assertIn("did not program", said)
        self.assertIn("lags", said)
        self.assertLess(len(m.sewing.pages), 0x400,
                        "it should stop rather than send the rest")
        self.assertEqual(m.resets, 0)

    def test_a_bank_with_no_autoselect_is_refused_with_the_reason(self):
        """What a real 180's data flash does, and why a refusal is right.

        Bank H'50 answered H'00 H'0E before and after the autoselect on the
        bench, so flash_identify calls it H'0A -- and yet the machine writes
        that region itself through boot ROM slot 3, which never identifies.
        A device whose program command works and whose autoselect does not
        is out of every download command's reach, and 'PS' would answer 'O'
        to every page while writing nothing, so stopping is the only honest
        thing to do. The refusal says all of that rather than just stopping.
        """
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x200)))
        m = self.machine(powered=False)
        del m.sewing.devices[0x50]       # reads back, takes no commands
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--rom-only", "--yes", "-w", "20"))
        self.assertIn("H'000ADC", said, "it should name the routine the "
                                        "machine writes that region with")
        self.assertIn("flash_write_block", said)
        self.assertIn("'PS'", said, "and why the one command that would not "
                                    "refuse is no use either")
        self.assertIn("no download path to bank H'50", said)
        self.assertIn("Nothing was written", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(m.resets, 0)

    def test_the_download_is_ended_rather_than_abandoned(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x200)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w",
                              "20"))
        self.assertIsNone(m.sewing.state,
                          "the last 'E' has to be turned down, or the ROM is "
                          "left waiting for another page")


# ---- the loader, for the banks the ROM will not write -----------------------

class Staged(Base):
    """The staged loader: RAM, four bytes of entry table, and 'G'.

    The fake cannot run H8 code, so what it checks before it answers the 'G'
    is that the bytes at the address in H'200004 are the loader the tool
    carries -- which is the one thing a host can get wrong. From there it
    speaks the loader's protocol and writes through a model of
    flash_write_block, which asks the device nothing.
    """

    def power_cycle_shortly(self, m, delay=0.8):
        t = threading.Timer(delay, m.power_on)
        t.daemon = True
        t.start()
        return t

    def no_autoselect(self, m):
        """Bank H'50 as the bench found it: it reads back, and takes no
        commands, so flash_identify calls it H'0A."""
        del m.sewing.devices[0x50]

    def entry(self, m):
        return bytes(m.sewing.mem[0x200000 + i] for i in range(8))

    def test_the_data_flash_is_written_through_the_loader(self):
        """The whole dance, from one end to the other."""
        want = body(2, 0x200)
        path = self.write_dump("source.bin", dump_with(data=want))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        before = self.entry(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()

        held = bytes(m.sewing.mem[flashtool.LOADER_ADDR + i]
                     for i in range(len(flashtool.LOADER)))
        self.assertEqual(held, flashtool.LOADER,
                         "every byte of the loader should be in RAM")
        self.assertEqual([addr for addr, _ in m.sewing.records],
                         [0x500000, 0x500100],
                         "each record carries its own address, so the pages "
                         "need not start at a bank boundary")
        self.assertEqual(b"".join(page for _, page in m.sewing.records),
                         want)
        self.assertEqual(
            bytes(m.sewing.mem[0x500000 + i] for i in range(len(want))),
            want, "and the bytes should be in the data flash")
        self.assertEqual(self.entry(m), before,
                         "H'200004 should be put back, and H'200000 -- the "
                         "longword the machine boots from, in the same page "
                         "-- should never have moved")
        self.assertIn("flash_write_block at H'000ADC", said,
                      "and it should say which entry point it went through")
        self.assertEqual(len(m.sewing.pages), 0,
                         "no ROM download command should have been used")
        self.assertEqual(m.resets, 1)

    def test_a_trim_that_is_not_a_whole_page_still_reaches_the_loader(self):
        """The loader takes whole pages, and nothing has to pad for it.

        A region trimmed at the last byte that is not H'FF rarely ends on a
        page boundary, and cut_region rounds it up to one before anything
        sees it -- so the sum the tool works out, the length 'L' is asked
        for and the pages the loader is handed are all the same thing. The
        guard in stream_loader is a backstop for that, not a path that runs.
        """
        want = body(2, 0x180)            # a page and a half
        path = self.write_dump("source.bin", dump_with(data=want))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("512 bytes (trimmed)", said)
        self.assertIn("checksum H'%08X matches" % (sum(want) + 0xFF * 0x80),
                      said, "the sum is over the rounded-up region, and the "
                            "machine's own sum of it should agree")
        self.assertEqual([addr for addr, _ in m.sewing.records],
                         [0x500000, 0x500100])
        self.assertEqual(
            bytes(m.sewing.mem[0x500000 + i] for i in range(0x200)),
            want + b"\xFF" * 0x80,
            "and the rest of the last page is the H'FF the image has there")
        self.assertEqual(m.resets, 1)

    def test_the_loader_reads_each_page_back_and_stops_at_a_bad_one(self):
        """Its status byte is about the page just sent, unlike 'PB'."""
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x200)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        m.sewing.drop_at = 0x500180      # one byte in the second page
        self.power_cycle_shortly(m)
        before = self.entry(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("did not read back as it was written", said)
        self.assertIn("H'500100", said, "and it should say which page")
        self.assertEqual(len(m.sewing.records), 2,
                         "it should stop at the page that failed")
        self.assertEqual(self.entry(m), before,
                         "the entry longword should still be put back")
        self.assertEqual(m.resets, 0, "and the machine not restarted")

    def test_a_jump_that_goes_nowhere_says_so_and_puts_the_entry_back(self):
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        m.sewing.loader_runs = False
        self.power_cycle_shortly(m)
        before = self.entry(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("did not announce itself", said)
        self.assertIn("nothing of the image has been sent", said)
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(self.entry(m), before)

    def test_digits_on_a_bank_with_no_autoselect_says_why_not(self):
        """'M' identifies the bank before it takes a digit, so --digits
        cannot reach a bank the loader exists for."""
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--digits", "--yes", "-w", "20"))
        self.assertIn("--digits is the ROM's 'M' command", said)
        self.assertIn("Nothing was written", said)
        self.assertEqual(len(m.sewing.records), 0)

    def test_a_bank_the_rom_can_write_does_not_go_near_the_loader(self):
        """The application flash identifies, so 'PB' writes it as before."""
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x200)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w",
                              "20"))
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(len(m.sewing.pages), 0x200)
        self.assertNotEqual(
            bytes(m.sewing.mem[flashtool.LOADER_ADDR + i] for i in range(4)),
            flashtool.LOADER[:4],
            "and no loader should have been written into RAM")


# ---- what the flash says it is ----------------------------------------------

class FlashId(Base):
    def power_cycle_shortly(self, m, delay=0.8):
        t = threading.Timer(delay, m.power_on)
        t.daemon = True
        t.start()
        return t

    def test_the_rom_code_follows_the_rom_including_its_fall_through(self):
        code = flashtool.rom_flash_code
        self.assertEqual(code(0x1F, 0xA4, False), 0x01)
        self.assertEqual(code(0x1F, 0x13, False), 0x02)
        self.assertEqual(code(0x1F, 0xDA, False), 0x03)
        # H'1F/H'D5 is tested three times on the way down and ends as H'09,
        # not the H'04 the first test gives it.
        self.assertEqual(code(0x1F, 0xD5, False), 0x09)
        self.assertEqual(code(0x01, 0xAD, False), 0x08)
        self.assertEqual(code(0x04, 0xD5, False), 0x09)
        self.assertEqual(code(0x33, 0x00, False), 0x00)
        self.assertEqual(code(0x90, 0x12, False), 0x00)
        # Unchanged bytes mean nothing decoded the command at all.
        self.assertEqual(code(0x1F, 0xA4, True), 0x0A)

    def test_no_rom_code_is_ever_six_or_seven(self):
        got = set()
        for mfr in range(0x100):
            for dev in range(0x100):
                got.add(flashtool.rom_flash_code(mfr, dev, False))
        self.assertNotIn(0x06, got)
        self.assertNotIn(0x07, got)

    def test_it_reads_the_device_out_of_both_banks(self):
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "-w", "20"))
        self.assertIn("H'200000", said)
        self.assertIn("H'500000", said)
        self.assertIn("H'1F H'A4", said)
        self.assertIn("Atmel H'1F/H'A4", said)
        self.assertIn("H'01", said)
        self.assertEqual(m.resets, 1, "nothing was written, so it restarts")

    def test_it_leaves_the_array_in_read_mode(self):
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "--bank=20", "-w", "20"))
        self.assertIn("back in read mode yes", said)
        self.assertEqual(m.sewing.autoselect, set(),
                         "the F0 reset has to put the array back")

    def test_a_part_with_no_write_path_is_named_as_such(self):
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x01, 0xAD)
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "--bank=20", "-w", "20"))
        self.assertIn("H'01 H'AD", said)
        self.assertIn("H'08", said)
        self.assertIn("'PB' only", said)

    def test_a_bank_that_does_not_decode_reads_as_not_flash(self):
        m = self.machine(powered=False)
        del m.sewing.devices[0x20]
        m.sewing.ram_banks.add(0x20)
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "--bank=20", "-w", "20"))
        self.assertIn("(unchanged)", said)
        self.assertIn("not flash", said)
        self.assertIn("memory rather than a flash device", said)

    def test_the_unlock_cells_are_put_back_when_they_were_stored(self):
        m = self.machine(powered=False)
        del m.sewing.devices[0x20]
        m.sewing.ram_banks.add(0x20)
        m.sewing.mem.fixed[0x205555] = 0x11
        m.sewing.mem.fixed[0x202AAA] = 0x22
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "--bank=20", "-w", "20"))
        self.assertIn("put back", said)
        self.assertEqual(m.sewing.mem.fixed[0x205555], 0x11)
        self.assertEqual(m.sewing.mem.fixed[0x202AAA], 0x22)

    def test_a_bank_with_no_autoselect_is_told_from_memory(self):
        """The distinction the bench needed: memory, or flash without one."""
        m = self.machine(powered=False)
        del m.sewing.devices[0x20]       # reads back, stores no command
        self.power_cycle_shortly(m)
        said = self.ok(self.run_tool(m, "flashid", "--bank=20", "-w", "20"))
        self.assertIn("(unchanged)", said)
        self.assertIn("more likely flash with no autoselect", said)
        self.assertNotIn("memory rather than a flash device", said)
        self.assertIn("H'000ADC", said)

    def test_the_boot_bank_is_refused(self):
        m = self.machine(powered=True)
        said = self.fails(self.run_tool(m, "flashid", "--bank=00", "-w", "2"))
        self.assertIn("boot flash", said)
        self.assertIn("instructions", said)

    def test_a_bank_that_is_not_two_hex_digits_is_refused(self):
        m = self.machine(powered=True)
        said = self.fails(self.run_tool(m, "flashid", "--bank=zz", "-w", "2"))
        self.assertIn("two hex digits", said)


if __name__ == "__main__":
    unittest.main(verbosity=2)
