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
        self.ram_banks = set()
        self.autoselect = set()
        self.unlock = {}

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
        if ch == b"M":
            self.state = ("maddr", b"")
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
            if self.devices.get((base >> 16) & 0xFF) != (0x1F, 0xA4):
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
                if (len(data) > 1 and self.mode != "off"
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

    def test_burnapp_streams_the_application_region(self):
        app = body(1, 0x200)
        path = self.write_dump("source.bin", dump_with(app=app))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("checksum", said)
        self.assertIn("matches", said)
        self.assertEqual(bytes(m.sewing.streamed), app)
        self.assertEqual(m.sewing.stream_base, APP_FIRST)
        self.assertEqual(m.resets, 1, "it should restart the machine after")

    def test_burndata_goes_to_the_data_flash(self):
        data = body(2, 0x100)
        path = self.write_dump("source.bin", dump_with(data=data))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burndata", path, "--trim", "--yes",
                              "-w", "20"))
        self.assertEqual(m.sewing.stream_base, DATA_FIRST,
                         "data flash is at H'500000, not the application's "
                         "H'200000")
        self.assertEqual(bytes(m.sewing.streamed), data)

    def test_burnapp_raises_the_rate_after_the_reset(self):
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "burnapp", path, "--trim", "--yes", "-n",
                              "--usebaud=115", "-w", "20"))
        self.assertEqual(m.rate, 115200, "the burn should run at 115200")
        self.assertEqual(m.rate_changes, 1)
        self.assertEqual(len(m.sewing.streamed), 0x100)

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
    def test_a_bank_that_is_not_the_atmel_part_refuses_the_stream(self):
        """The failure a real 180 gave: 'V' once the address was in.

        The ROM identifies the flash before it will take a digit of data, so
        nothing is written. The next character the host sends collects that
        'V' as if it were its own echo, which is why the tool looks for it
        between the address and the data instead.
        """
        path = self.write_dump("source.bin", dump_with(app=body(1, 0x100)))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x01, 0xAD)       # an AMD part, not Atmel
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--trim", "--yes",
                                        "-w", "20"))
        self.assertIn("did not identify", said)
        self.assertIn("Nothing was written", said)
        self.assertIn("flashid", said)
        self.assertEqual(len(m.sewing.streamed), 0)
        self.assertEqual(m.resets, 0)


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
