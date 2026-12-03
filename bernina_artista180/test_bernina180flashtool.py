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
import struct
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
        # An address whose next page read comes back wrong while the ROM's
        # own 'L' still reports the truth. Page reads and 'L' are the same
        # memory in here, so an undetected link error has to be staged.
        self.lie_at = None
        self.devices = {0x20: (0x1F, 0xA4), 0x50: (0x1F, 0xA4)}
        self.ram_banks = set()
        # Where a write is answered, as measured on a real machine. The
        # on-chip RAM is 512 bytes at H'FFFD10 -- section 15 of the H8/3003
        # manual, not the 2K the reconstruction's boot.ld assumes -- and
        # two staged burns aimed below it, at H'FFF000 and H'FFF800, were
        # refused on their first byte. The external range is 128K at the
        # bottom of area 1, which `ramprobe` found a byte per 4K and which
        # contains the 57 addresses between H'114DC7 and H'11BBAA that the
        # original application stores to.
        self.ram = [(0xFFFD10, 0xFFFF0F), (0x100000, 0x11FFFF)]
        self.autoselect = set()
        self.unlock = {}
        self.pages = bytearray()     # what a 'PB' download delivered
        self.page_base = None
        self.fail_page_at = None     # a page whose status comes back 'V'
        self.raw_window = False      # taking the 256 bytes of a page
        self.m_refuses = False       # 'M' says 'V' whatever the device is
        self.records = []            # (address, page) the loader was given
        self.loader_runs = True      # whether a jump to it goes anywhere
        self.workspace = None        # what it was told to stand on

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
        # It asks for its workspace before anything else, because until it
        # has that it has nowhere to stand: the on-chip RAM is 512 bytes
        # and the boot ROM's, so the page buffer and the loader's own stack
        # are both in whatever the host names here.
        self.state = ("lwork", b"")
        self.raw_window = True
        return b"O"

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

    def pb_erases(self, bank):
        """Whether 'PB' on this bank is the path that erases sectors.

        download_stream_a4 hands a page to the DMA and programs it, and an
        Atmel page write erases the page it writes. download_stream_amd --
        the H'AD and H'D5 devices -- has to erase first, and does it a whole
        64K sector at a time:

            if ((addr & 0xFFFF) == 0) flash_erase_sector(addr);

        on every page, which the first page of a bank always satisfies. So a
        download that starts at a bank boundary and sends one page leaves
        the other 65280 bytes erased.
        """
        mfr, dev = self.devices.get(bank, (None, None))
        return mfr is not None and dev in (0xAD, 0xD5)

    def erase_sector(self, addr):
        for i in range(0x10000):
            self.mem.fixed[(addr + i) & 0xFFFFFF] = 0xFF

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
        if letter == b"N" and self.lie_at is not None:
            at = int(digits[:6], 16)
            if at <= self.lie_at < at + 256:
                page = bytearray(self.mem[at + i] for i in range(256))
                page[self.lie_at - at] ^= 0xFF
                self.lie_at = None
                return bytes(page) + b"O"
        if letter == b"w":
            addr = int(digits[:6], 16)
            value = int(digits[6:], 16)
            bank = (addr >> 16) & 0xFF
            if (bank in self.ram_banks
                    or any(lo <= addr <= hi for lo, hi in self.ram)):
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
        if self.state is not None and self.state[0] == "lwork":
            digits = self.state[1] + ch
            if len(digits) < 3:
                self.state = ("lwork", digits)
                return b""
            self.workspace = int.from_bytes(digits, "big")
            self.raw_window = False
            self.state = ("lwait",)
            return b"E"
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
            # Where the ROM does it: after the 'Y' comes in and before the
            # echo of it goes out.
            if (addr & 0xFFFF) == 0 and self.pb_erases(addr >> 16):
                self.erase_sector(addr)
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
        # No stdin: `confirm` asks only of a terminal, and a run of these
        # tests from one must not sit waiting for an answer.
        # In the scratch directory, not the repository: openentry writes
        # the sector it is about to erase into the working directory.
        return subprocess.run(cmd, stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, env=env,
                              cwd=kw.get("cwd", self.dir),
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

    def power_cycle_shortly(self, m, delay=0.8):
        """The off-and-on a burn waits for. power_on re-announces whether or
        not the machine was already running, so this stands in for both."""
        t = threading.Timer(delay, m.power_on)
        t.daemon = True
        t.start()
        return t

    def entry_sector(self, m):
        """The machine's own H'200000 to H'20FFFF.

        A dump that one bank is going to be written out of has to be a dump
        of this machine, and a burn now says so over this sector -- so a
        fixture standing in for such a dump has to carry it. The machine
        starts out with its identity block in there, which it did not learn
        from us.
        """
        return m.sewing_mem.span(0x200000, 0x200000 + 0x10000)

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

    def test_a_file_of_the_wrong_size_says_both_sizes_it_takes(self):
        p = self.write_dump("short.bin", b"\x00" * 1024)
        with self.assertRaises(flashtool.ToolError) as caught:
            flashtool.load_image(p, flashtool.DATA_REGION)
        said = str(caught.exception)
        self.assertIn("16777216", said)
        self.assertIn("1048576", said, "and the data flash on its own")

    def test_a_file_that_is_one_region_is_taken_as_that_region(self):
        """What `downloadimage --region` writes is what the burns take.

        16 MiB off a machine at 19200 is four hours, so a copy of the data
        flash before it is written is a ranged read or nothing. A file this
        tool writes being one it will not read back would make that copy
        useless.
        """
        want = body(3, DATA_END - DATA_FIRST)
        p = self.write_dump("data.bin", want)
        image = flashtool.load_image(p, flashtool.DATA_REGION)
        self.assertEqual(len(image), flashtool.SPACE_END)
        self.assertEqual(image[DATA_FIRST:DATA_END], want)
        self.assertEqual(set(image[:DATA_FIRST]), {0xFF},
                         "nothing outside the region is used")
        self.assertEqual(set(image[DATA_END:]), {0xFF})

    def test_a_full_dump_is_still_a_full_dump(self):
        image = dump_with(data=body(4, 0x1000))
        p = self.write_dump("whole.bin", image)
        self.assertEqual(flashtool.load_image(p, flashtool.DATA_REGION),
                         image)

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

    def test_a_region_is_read_on_its_own(self):
        """Why --region exists: 16 MiB at 19200 is four hours.

        The data flash is 1 MiB of it, and a copy of what the machine holds
        there has to exist before the loader writes over it -- the bank H'20
        rewrite taught that much. A ranged read is the only way to take one
        in a sitting, and burndata takes the file it writes.
        """
        m = self.machine()
        out = self.path("data.bin")
        r = self.run_tool(m, "downloadimage", out, "--region", "data",
                          timeout=900)
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("H'500000 to H'5FFFFF", said)
        self.assertEqual(os.path.getsize(out), DATA_END - DATA_FIRST)
        with open(out, "rb") as f:
            got = f.read()
        self.assertEqual(got, m.sewing_mem.span(DATA_FIRST, DATA_END),
                         "the file is the region and nothing else")

    def test_a_region_read_is_the_region_the_burn_writes(self):
        """Read it, then burn it back: the two commands have to agree about
        what the file is, or the copy is no use."""
        m = self.machine()
        out = self.path("data.bin")
        self.ok(self.run_tool(m, "downloadimage", out, "--region", "data",
                              timeout=900))
        before = m.sewing_mem.span(DATA_FIRST, DATA_END)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", out, "--yes", "--trim", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("the data flash on its own", said)
        self.assertEqual(m.sewing_mem.span(DATA_FIRST, DATA_END), before,
                         "writing back what was read changes nothing")

    def test_a_range_of_pages_is_read_on_its_own(self):
        """Eight pages, because that is what the loader's multi-page run
        wrote and a 1 MiB read to look at 2K is not a check anyone does."""
        m = self.machine()
        out = self.path("range.bin")
        r = self.run_tool(m, "downloadimage", out,
                          "--first", "5E0000", "--last", "5E07FF")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("H'5E0000 to H'5E07FF", said)
        self.assertEqual(os.path.getsize(out), 0x800)
        with open(out, "rb") as f:
            self.assertEqual(f.read(), m.sewing_mem.span(0x5E0000, 0x5E0800))

    def test_a_range_that_is_not_whole_pages_is_refused(self):
        """Rounded rather than refused, the file's first byte would not be
        the address that was asked for -- a trap to read months later."""
        said = self.fails(self.run_tool(None, "downloadimage",
                                        self.path("x.bin"),
                                        "--first", "5E0040",
                                        "--last", "5E0750"))
        self.assertIn("whole 256-byte pages", said)
        self.assertIn("H'5E0000 to H'5E07FF", said, "and name the pages")
        self.assertFalse(os.path.exists(self.path("x.bin")),
                         "and not open the file first")

    def test_the_two_ways_of_saying_what_to_read_do_not_mix(self):
        said = self.fails(self.run_tool(None, "downloadimage",
                                        self.path("x.bin"), "--region", "data",
                                        "--first", "5E0000",
                                        "--last", "5E07FF"))
        self.assertIn("pass one of them", said)

    def test_first_without_last_says_which_is_missing(self):
        said = self.fails(self.run_tool(None, "downloadimage",
                                        self.path("x.bin"),
                                        "--first", "5E0000"))
        self.assertIn("only --first was given", said)
        said = self.fails(self.run_tool(None, "downloadimage",
                                        self.path("x.bin"),
                                        "--last", "5E07FF"))
        self.assertIn("only --last was given", said)

    def test_a_range_the_wrong_way_round_or_off_the_end(self):
        for a, b, want in (("5E0800", "5E0000", "is below"),
                           ("FFFF00", "1000000", "past the end")):
            said = self.fails(self.run_tool(None, "downloadimage",
                                            self.path("x.bin"),
                                            "--first", a, "--last", b))
            self.assertIn(want, said)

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
    def one_bank_dump(self, bank, content, m=None):
        """A dump with content in one bank of the application region.

        With [m], a dump of that machine: its entry sector goes in as it
        stands, which is what makes the dump this machine's and the write
        of one other bank something a burn will agree to.
        """
        image = bytearray(dump_with(app=body(1, 0x100)))
        image[bank << 16:(bank + 1) << 16] = content
        if m is not None:
            image[0x200000:0x210000] = self.entry_sector(m)
        return bytes(image)

    def test_one_bank_is_written_and_the_rest_of_the_region_is_not(self):
        """--bank, which exists so that the 'PB' path can be exercised
        somewhere that is not the sector the machine boots from.

        On this machine bank H'20 is code H'08, which download_stream_amd
        serves: it erases a 64K sector at a bank boundary and polls nothing
        between bytes. Neither had ever run on hardware, and the sector that
        holds H'200004 is the worst place to find out. A bank of pattern
        data is the same path and costs nothing but a rerun.
        """
        want = body(9, 0x10000)
        m = self.machine(powered=False)
        # A dump of this machine, because writing one bank out of a dump
        # leaves the other thirty-one to say whether the dump is this
        # machine's at all, and the burn now asks.
        path = self.write_dump("src.bin", self.one_bank_dump(0x2E, want, m))
        # [devices] is keyed by bank, but a real part covers a whole region:
        # the ROM issues its unlock at bank+H'5555 and the device decodes
        # only the low address lines, which is why 'PB' can take a bank
        # number at all. So both banks answer as the bench found H'20.
        m.sewing.devices[0x20] = (0x04, 0xAD)
        m.sewing.devices[0x2E] = (0x04, 0xAD)
        self.power_cycle_shortly(m)
        # Before, not "no key in [fixed]": the machine starts out holding
        # its identity block at H'200100, which it did not learn from us.
        before = bytes(m.sewing.mem[0x200000 + i] for i in range(0x10000))
        r = self.run_tool(m, "burnapp", path, "--bank=2E", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("H'2E0000", said)
        self.assertIn("bank H'2E", said)
        self.assertEqual(m.sewing.page_base, 0x2E0000,
                         "the download should start at that bank")
        self.assertEqual(len(m.sewing.pages), 0x10000,
                         "all 256 pages of it")
        self.assertEqual(bytes(m.sewing.mem[0x2E0000 + i]
                               for i in range(0x10000)), want)
        # And not a byte of the bank the entry table is in.
        after = bytes(m.sewing.mem[0x200000 + i] for i in range(0x10000))
        self.assertEqual(after, before,
                         "H'200000 to H'20FFFF should be untouched")

    def test_a_bank_outside_the_region_is_refused(self):
        path = self.write_dump("src.bin", self.one_bank_dump(0x2E,
                                                             body(9, 0x10000)))
        said = self.fails(self.run_tool(None, "burnapp", path, "--bank=50",
                                        "--yes"))
        self.assertIn("H'500000", said)
        self.assertIn("application flash is H'200000 to H'3FFFFF", said)
        self.assertIn("Nothing was written", said)

    def test_a_blank_bank_is_refused_rather_than_written_as_erased(self):
        """Programming H'FF over an erased sector proves nothing, and the
        four blank banks of this dump are the ones most tempting to try."""
        image = bytearray(dump_with(app=body(1, 0x100)))
        image[0x240000:0x250000] = b"\xFF" * 0x10000
        path = self.write_dump("src.bin", bytes(image))
        said = self.fails(self.run_tool(None, "burnapp", path, "--bank=24",
                                        "--yes"))
        self.assertIn("blank", said)
        self.assertIn("H'240000 to H'24FFFF", said)

    def test_a_bank_that_is_not_two_hex_digits_is_refused(self):
        path = self.write_dump("src.bin", self.one_bank_dump(0x2E,
                                                             body(9, 0x10000)))
        for bad in ("2", "2EE", "zz"):
            said = self.fails(self.run_tool(None, "burnapp", path,
                                            "--bank=%s" % bad, "--yes"))
            self.assertIn("two hex digits", said)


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


    def no_autoselect(self, m):
        """Bank H'50 as the bench found it: it reads back, and takes no
        commands, so flash_identify calls it H'0A."""
        del m.sewing.devices[0x50]

    def entry(self, m):
        return bytes(m.sewing.mem[0x200000 + i] for i in range(8))

    def test_a_bank_20_that_is_not_the_a4_part_stops_before_the_install(self):
        """What the bench did to the first run that got this far.

        The loader went into RAM at H'101000 and read back byte for byte,
        and then 'M' refused bank H'20 -- which the commit that added
        flashid had already established about this machine. Half a minute
        of install spent on a door that was never going to open. The bank
        is identified before any of that now.
        """
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        m.sewing.devices[0x20] = (0x04, 0xAD)       # code H'08: 'PB' only
        self.power_cycle_shortly(m)
        before = self.entry(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                       "--yes", "-w", "20"))
        self.assertIn("H'04 H'AD", said, "it should say what the bank is")
        self.assertIn("H'200004", said)
        self.assertIn("five indirect jumps", said)
        self.assertIn("64K sector", said)
        self.assertIn("openentry", said, "and name the way through")
        self.assertIn("paid once", said)
        self.assertIn("no flash has been touched", said)
        # The point of the change: nothing of the loader went in first.
        self.assertNotIn("writing the 194-byte loader", said)
        # Not "nothing was written in that range" -- the workspace probe
        # writes and restores five bytes of it, which is its job. What must
        # not be there is the loader.
        in_ram = bytes(m.sewing.mem[flashtool.LOADER_ADDR + i]
                       for i in range(len(flashtool.LOADER)))
        self.assertNotEqual(in_ram, flashtool.LOADER,
                            "the loader should not have been installed")
        self.assertEqual(self.entry(m), before)
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(m.resets, 0)

    def test_a_bank_20_that_answers_nothing_has_no_path_at_all(self):
        """Both banks silent: the loader cannot be reached, and saying so is
        the whole of what this tool can do about it."""
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        del m.sewing.devices[0x20]
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                       "--yes", "-w", "20"))
        self.assertIn("cannot be reached on this machine at all", said)
        self.assertIn("flashid", said)
        self.assertNotIn("writing the 194-byte loader", said)
        self.assertEqual(len(m.sewing.records), 0)

    def test_the_default_address_is_inside_the_measured_ram(self):
        """The default is H'101000, which `ramprobe` found on a machine, so
        a plain run says nothing about being outside the map.
        """
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertNotIn("outside the only external RAM", said)
        self.assertNotIn("on-chip RAM", said)
        lo, hi = flashtool.EXTERNAL_RAM
        self.assertTrue(lo <= flashtool.LOADER_ADDR
                        and (flashtool.LOADER_ADDR + flashtool.LOADER_LEN - 1
                             <= hi),
                        "the default and its workspace should fit the map")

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

    def test_the_workspace_is_tried_before_anything_is_written(self):
        """What the bench did to the first two attempts at this.

        H'FFF000 and then H'FFF800 were both read off wrong figures for the
        H8/3003's RAM. It is 512 bytes at H'FFFD10, not 2K at H'FFF710, so
        both were in the external space below it, where an artista 180 has
        nothing -- and each was refused on its first byte by a real machine.

        The page buffer and the loader's own stack are the part the loader
        cannot report on, because it is standing on the stack by the time it
        can say anything. So the workspace is tried from this end, with
        write-and-read-back at its corners and middle, before a single byte
        of the loader goes anywhere.
        """
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        before = self.entry(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                       "--loader-addr", "FFF000",
                                       "--yes", "-w", "20"))
        # The map note comes first and names the reason; the probe's
        # refusal follows and names the address.
        self.assertIn("outside the only external RAM", said)
        self.assertIn("H'FFF100 does not hold what is written to it", said)
        self.assertIn("page buffer", said)
        self.assertIn("ramprobe", said, "and it should say how to find RAM")
        self.assertIn("Nothing has been written", said)
        self.assertEqual(self.entry(m), before,
                         "the entry table should never have been written")
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(m.resets, 0)

    def test_code_that_will_not_stay_in_ram_stops_on_the_first_byte(self):
        """The other half: a workspace that is RAM and code that is not.

        H'0FFF80 puts the workspace inside area 1 and the code across the
        boundary below it, so the corners pass and the install does not.
        Every 'w' reads its own byte back inside the machine, so the first
        one that does not says which address and what it read instead.
        """
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        before = self.entry(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                       "--loader-addr", "0FFF80",
                                       "--yes", "-w", "20"))
        self.assertIn("H'0FFF80 would not take", said)
        self.assertIn("reads back as", said, "and say what is there instead")
        # It is below the measured RAM, so it is named as such before it is
        # tried -- the note that would have caught both failed bench runs.
        self.assertIn("outside the only external RAM that has been "
                      "measured", said)
        self.assertIn("no flash has been touched", said)
        self.assertEqual(self.entry(m), before)
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(m.resets, 0)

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

class Range(Base):
    """--first/--last on a burn: the write is as wide as the change.

    The loader carries an address with every page, so there is no reason
    for the smallest write to be a whole 64K bank. What makes this worth
    having is not speed: it is that the pages a write does not name are the
    pages it cannot spoil, and every page it does name has to be right in
    the file -- so naming fewer of them is naming less that can be wrong.
    """

    def no_autoselect(self, m):
        del m.sewing.devices[0x50]

    def dump_at(self, addr, content):
        image = bytearray(dump_with())
        image[addr:addr + len(content)] = content
        return bytes(image)

    def test_a_range_of_pages_is_the_only_thing_written(self):
        want = body(3, 0x200)
        path = self.write_dump("src.bin", self.dump_at(0x500300, want))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        before = (bytes(m.sewing.mem[0x500200 + i] for i in range(0x100)),
                  bytes(m.sewing.mem[0x500500 + i] for i in range(0x100)))
        r = self.run_tool(m, "burndata", path, "--first", "500300",
                          "--last", "5004FF", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("data flash H'500300 to H'5004FF, 512 bytes", said)
        self.assertEqual([addr for addr, _ in m.sewing.records],
                         [0x500300, 0x500400],
                         "two pages, starting where it was told to")
        self.assertEqual(
            bytes(m.sewing.mem[0x500300 + i] for i in range(0x200)), want)
        self.assertEqual(
            (bytes(m.sewing.mem[0x500200 + i] for i in range(0x100)),
             bytes(m.sewing.mem[0x500500 + i] for i in range(0x100))),
            before, "the pages either side should not have been touched")
        self.assertIn("checksum H'%08X matches" % sum(want), said)
        self.assertEqual(m.resets, 1)

    def test_a_range_that_is_not_whole_pages_is_refused(self):
        """Rounding it would write bytes the file holds but nobody named."""
        path = self.write_dump("src.bin",
                               self.dump_at(0x500300, body(3, 0x200)))
        said = self.fails(self.run_tool(None, "burndata", path, "--first",
                                        "500310", "--last", "5004FF",
                                        "--yes"))
        self.assertIn("whole 256-byte page", said)
        self.assertIn("H'500300 to H'5004FF", said,
                      "and name the pages that hold what was asked for")
        self.assertIn("as the machine has them", said)

    def test_a_range_outside_the_region_is_refused(self):
        path = self.write_dump("src.bin",
                               self.dump_at(0x500300, body(3, 0x200)))
        said = self.fails(self.run_tool(None, "burndata", path, "--first",
                                        "4FFF00", "--last", "5000FF",
                                        "--yes"))
        self.assertIn("H'4FFF00 to H'5000FF", said)
        self.assertIn("data flash, which is H'500000 to H'5FFFFF", said)
        self.assertIn("Nothing was written", said)

    def test_a_range_and_a_bank_together_are_refused(self):
        path = self.write_dump("src.bin",
                               self.dump_at(0x500300, body(3, 0x200)))
        said = self.fails(self.run_tool(None, "burndata", path, "--bank=50",
                                        "--first", "500300", "--last",
                                        "5004FF", "--yes"))
        self.assertIn("both say which part", said)

    def test_half_a_range_is_refused(self):
        path = self.write_dump("src.bin",
                               self.dump_at(0x500300, body(3, 0x200)))
        for args, named in ((("--first", "500300"), "first"),
                            (("--last", "5004FF"), "last")):
            said = self.fails(self.run_tool(None, "burndata", path, *args))
            self.assertIn("--first and --last go together", said)
            self.assertIn("only --%s was given" % named, said)

    def test_a_range_inside_a_bank_the_rom_writes_is_refused(self):
        """'PB' is told a bank and starts at its base, so there is nowhere
        in the command to say a page. Refused with the reason rather than
        left to Link.stream_pages, which would say it after the confirm,
        the identify and the estimate had all gone by.
        """
        app = bytearray(b"\xFF" * 0x10000)
        app[0x300:0x500] = body(3, 0x200)
        image = bytearray(dump_with(app=body(1, 0x100)))
        image[0x2E0000:0x2F0000] = app
        path = self.write_dump("src.bin", bytes(image))
        m = self.machine(powered=False)
        m.sewing.devices[0x20] = (0x04, 0xAD)
        m.sewing.devices[0x2E] = (0x04, 0xAD)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burnapp", path, "--first",
                                        "2E0300", "--last", "2E04FF",
                                        "--other-machine", "--yes", "-w",
                                        "20"))
        self.assertIn("takes a bank number", said)
        self.assertIn("H'2E0000", said, "and name where they would land")
        self.assertIn("--digits", said, "and the way to write an address")
        self.assertIn("Nothing was written", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(len(m.sewing.records), 0)
        self.assertEqual(m.resets, 0)

    def test_a_range_with_trim_is_refused(self):
        """--trim cuts the H'FF off the end; a range says where the end is.
        Together they would stop short of the address asked for."""
        path = self.write_dump("src.bin",
                               self.dump_at(0x500300, body(3, 0x200)))
        said = self.fails(self.run_tool(None, "burndata", path, "--first",
                                        "500300", "--last", "5004FF",
                                        "--trim", "--yes"))
        self.assertIn("Pass one of them", said)
        self.assertIn("H'5004FF", said)


class Whose(Base):
    """Whose application the machine is holding, asked before any write.

    The bank that had to be recovered was written out of another firmware
    generation's dump, and nothing in the tool was asking. One 'L' over the
    sector at H'200000 answers it, and the answer is bounded: every artista
    180 of a generation has the same application, so a match says the file
    carries this generation's application unaltered, not that it was read
    off this machine. Nothing the boot ROM can reach tells two machines of
    one generation apart.
    """

    def no_autoselect(self, m):
        del m.sewing.devices[0x50]

    def dump_of(self, m, data=b""):
        """A dump that is this machine's, with something for the data flash."""
        image = bytearray(dump_with(data=data))
        image[0x200000:0x210000] = self.entry_sector(m)
        return bytes(image)

    def test_a_dump_of_this_machine_is_recognised(self):
        m = self.machine(powered=False)
        self.no_autoselect(m)
        path = self.write_dump("src.bin", self.dump_of(m, body(4, 0x100)))
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("the machine and this file both say they are", said)
        self.assertIn("NMMV01.00", said)
        self.assertIn("the vector table and the identity block", said)
        self.assertIn("it matches: H'%08X"
                      % flashtool.local_sum(self.entry_sector(m)), said)
        self.assertEqual(len(m.sewing.records), 1)
        self.assertEqual(m.resets, 1)

    def test_another_machines_dump_is_refused_before_anything_is_written(self):
        """What would have stopped the bank that had to be recovered."""
        path = self.write_dump("src.bin", dump_with(app=body(1, 0x100),
                                                    data=body(4, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("another machine's or another generation's", said)
        self.assertIn("H'200000 to H'20FFFF", said)
        self.assertIn("Nothing was written", said)
        self.assertIn("--region app", said, "and say how to get a dump that "
                                            "is this machine's")
        self.assertIn("--other-machine", said)
        self.assertEqual(len(m.sewing.records), 0,
                         "the loader should never have run")
        self.assertEqual(m.resets, 0)

    def test_other_machine_writes_it_anyway(self):
        path = self.write_dump("src.bin", dump_with(app=body(1, 0x100),
                                                    data=body(4, 0x100)))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--other-machine",
                          "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("not the same application", said)
        self.assertIn("belongs to the machine the file came from", said)
        self.assertEqual(len(m.sewing.records), 1,
                         "and then it writes what it was told to")

    def test_a_dump_from_before_the_door_was_opened_still_matches(self):
        """`openentry` moves four bytes of that sector for good. A dump
        taken before it was run differs there and nowhere else, and
        refusing it would refuse every dump anyone already has."""
        m = self.machine(powered=False)
        self.no_autoselect(m)
        path = self.write_dump("src.bin", self.dump_of(m, body(4, 0x100)))
        for i, b in enumerate(struct.pack(">I", flashtool.LOADER_ADDR)):
            m.sewing_mem.fixed[0x200004 + i] = b
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("H'200004 pointing at the loader", said)
        self.assertEqual(len(m.sewing.records), 1)

    def test_the_region_on_its_own_carries_no_application_to_check(self):
        """A file that is the data flash and nothing else: honest about
        what it cannot say rather than refusing it."""
        data = bytearray(b"\xFF" * (DATA_END - DATA_FIRST))
        data[0:0x100] = body(4, 0x100)
        path = self.write_dump("data.bin", bytes(data))
        m = self.machine(powered=False)
        self.no_autoselect(m)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("carries no application", said)
        self.assertIn("full 16 MiB dump", said)
        self.assertEqual(len(m.sewing.records), 1)

    def test_a_write_over_the_sector_itself_has_nothing_to_compare(self):
        """burnapp of the whole region replaces the sector the check reads,
        so there is nothing in the machine that outlives the write."""
        path = self.write_dump("src.bin", dump_with(app=body(1, 0x200)))
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "burnapp", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("part of what this write replaces", said)
        self.assertIn("nothing there left to check", said)


class WhichSpace(Base):
    """Which processor is answering, asked before the array is.

    H'57FF80 reads H'B4 H'A5 in the sewing machine's own space and
    something else through the bridge to the embroidery module. `probe`,
    `flashid` and `downloadimage` have always looked; the two commands
    that erase did not, and a `burndata` of a full dump ran in the module's
    space, out of a dump of the module, as far as naming the module's own
    boot sector as the thing to erase. The file and the device agreed with
    each other on both of the other checks, because they were the same
    wrong processor.

    The fake's own bridge is a different mechanism from this; what these
    check is that the command reads the sentinel and stops, whatever put
    the link where it is.
    """

    def wrong_space(self, m):
        m.sewing_mem.fixed[0x57FF80] = 0xFF

    def test_a_burn_in_the_wrong_space_is_refused(self):
        path = self.write_dump("src.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        del m.sewing.devices[0x50]
        self.wrong_space(m)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("not the sewing machine", said)
        self.assertIn("H'57FF80", said)
        self.assertIn("SRMV", said, "and name what the module's block says")
        self.assertIn("probe", said, "and the way back")
        self.assertIn("no flash has been touched", said)
        self.assertEqual(len(m.sewing.records), 0,
                         "the loader should never have run")
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(m.resets, 0)

    def test_openentry_in_the_wrong_space_is_refused(self):
        """It erases 64K of whatever is answering, so this is the worst
        command to run in the wrong space and the furthest from noticing:
        the sector is read off the device and written back to it."""
        m = self.machine(powered=False)
        self.wrong_space(m)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", "--yes", "-w", "20"))
        self.assertIn("not the sewing machine", said)
        self.assertIn("H'57FF80", said)
        self.assertIn("no flash has been touched", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(len(m.sewing.streamed), 0)
        self.assertEqual(m.resets, 0)

    def test_the_sentinel_is_read_before_the_array_is_touched(self):
        """Ordering, not wording: read_flash_id drives the array's command
        interface, and it should not have been driven at all."""
        path = self.write_dump("src.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        del m.sewing.devices[0x50]
        self.wrong_space(m)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertNotIn("answers H'", said,
                         "no bank should have been identified")
        self.assertNotIn("checking the application", said,
                         "and the sums come after the space, not before")


class FlashId(Base):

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


# ---- the map the loader needs, measured rather than argued about -----------

class RamProbe(Base):
    """`ramprobe`, which exists because reasoning about this part's RAM map
    was wrong twice: H'FFF000 from a figure of 4K, then H'FFF800 from the
    reconstruction's boot.ld, and the machine refused both on their first
    byte. The chip has 512 bytes at H'FFFD10 and the boot ROM has nearly all
    of them, so the staged loader has to live in external RAM -- and where
    that is, nothing in the repository says.
    """


    def both(self, r):
        """Its map goes to stdout and its progress to stderr."""
        self.assertEqual(r.returncode, 0,
                         "exit %d\n%s" % (r.returncode, r.stderr.decode()))
        return r.stdout.decode() + r.stderr.decode()

    def test_it_finds_where_the_machine_answers_and_where_it_does_not(self):
        """The fake answers in area 1 from H'100000 up, and not below it."""
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        said = self.both(self.run_tool(m, "ramprobe", "--first", "0FFF00",
                                       "--last", "100300", "--step", "100",
                                       "-w", "20"))
        self.assertIn("H'0FFF00  -", said)
        for addr in ("H'100000", "H'100100", "H'100200", "H'100300"):
            self.assertIn("%s  writable" % addr, said)
        # Four steps of H'100 that answer are one run of a kilobyte, not
        # four runs of a byte: what is being mapped is the step.
        self.assertIn("H'100000 to H'1003FF", said)
        self.assertNotIn("(one step)", said)
        # It crosses a bank boundary, so it says what it is about to touch.
        self.assertIn("writes one byte into every step", said)
        self.assertEqual(m.resets, 1, "nothing was written, so it restarts")

    def test_a_sweep_inside_one_bank_does_not_warn_about_the_bus(self):
        """The caution is for a sweep across territory nothing has
        identified, not for a look at somewhere already known to be RAM.
        """
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        said = self.both(self.run_tool(m, "ramprobe", "--first", "100000",
                                       "--last", "100300", "--step", "100",
                                       "-w", "20"))
        self.assertNotIn("writes one byte into every step", said)
        self.assertIn("H'100000 to H'1003FF", said)

    def test_a_gap_breaks_a_run_and_a_lone_step_is_named_as_one(self):
        m = self.machine(powered=False)
        # A hole in the middle of area 1, the width of one step.
        m.sewing.ram = [(0x100000, 0x1000FF), (0x100200, 0x1002FF)]
        self.power_cycle_shortly(m)
        said = self.both(self.run_tool(m, "ramprobe", "--first", "100000",
                                       "--last", "100300", "--step", "100",
                                       "-w", "20"))
        self.assertIn("H'100100  -", said)
        self.assertIn("H'100000 to H'1000FF  (one step)", said)
        self.assertIn("H'100200 to H'1002FF  (one step)", said)

    def test_nothing_answering_is_said_plainly(self):
        m = self.machine(powered=False)
        m.sewing.ram = []
        self.power_cycle_shortly(m)
        said = self.both(self.run_tool(m, "ramprobe", "--first", "100000",
                                       "--last", "100100", "--step", "100",
                                       "-w", "20"))
        self.assertIn("nothing between H'100000 and H'100100", said)
        self.assertNotIn("writable at step", said)

    def test_a_probe_leaves_every_byte_as_it_found_it(self):
        """The point of reading first and restoring in a finally: this is
        run against a machine whose memory may be holding something.
        """
        m = self.machine(powered=False)
        at = [0x100000, 0x100100, 0x100200]
        for n, addr in enumerate(at):
            m.sewing.mem.fixed[addr] = 0x10 + n
        self.power_cycle_shortly(m)
        self.both(self.run_tool(m, "ramprobe", "--first", "100000",
                                "--last", "100200", "--step", "100",
                                "-w", "20"))
        for n, addr in enumerate(at):
            self.assertEqual(m.sewing.peek(addr), 0x10 + n,
                             "H'%06X came back as something else" % addr)
        self.assertNotIn(flashtool.PROBE_BYTES[0],
                         [m.sewing.peek(a) for a in at])

    def test_the_on_chip_registers_are_never_written(self):
        m = self.machine(powered=False)
        self.power_cycle_shortly(m)
        said = self.both(self.run_tool(m, "ramprobe", "--first", "FFFE00",
                                       "--last", "FFFFFF", "--step", "40",
                                       "-w", "20"))
        self.assertIn("left alone", said)
        self.assertIn("H'%06X" % flashtool.REGISTERS_FIRST, said)
        for addr in range(flashtool.REGISTERS_FIRST, 0x1000000, 0x40):
            self.assertNotIn("H'%06X  " % addr, said,
                             "a register was probed")

    def test_a_range_with_nothing_in_it_is_refused_before_the_link(self):
        said = self.fails(self.run_tool(None, "ramprobe", "--first", "100300",
                                        "--last", "100000"))
        self.assertIn("--last is before --first", said)

    def test_a_step_of_zero_is_refused(self):
        said = self.fails(self.run_tool(None, "ramprobe", "--step", "0"))
        self.assertIn("--step is at least 1", said)

    def test_a_range_wholly_inside_the_registers_is_refused(self):
        said = self.fails(self.run_tool(None, "ramprobe", "--first", "FFFF20",
                                        "--last", "FFFFFF", "--step", "10"))
        self.assertIn("nothing to probe", said)
        self.assertIn("on-chip registers", said)

    def test_runs_are_steps_apart_and_not_bytes_apart(self):
        """The arithmetic on its own, because the sweep that shows it up is
        the slow one: a whole bank at step H'100 is 256 round trips.
        """
        at_a_byte = [(0x100000, True), (0x100001, True), (0x100003, True)]
        self.assertEqual(flashtool.runs(at_a_byte, 1),
                         [(0x100000, 0x100001, 2), (0x100003, 0x100003, 1)])
        by_pages = [(0x100000, True), (0x100100, True), (0x100200, False),
                    (0x100300, True)]
        self.assertEqual(flashtool.runs(by_pages, 0x100),
                         [(0x100000, 0x1001FF, 2), (0x100300, 0x1003FF, 1)])
        self.assertEqual(flashtool.runs([], 0x10000), [])
        self.assertEqual(flashtool.runs([(0, False)], 0x10000), [])


# ---- the one-time door into RAM ---------------------------------------------

class OpenEntry(Base):
    """`openentry`, which exists because of what the bench did to the first
    run that got as far as the entry patch.

    The loader went into RAM at H'101000 and read back byte for byte, and
    then 'M' refused bank H'20: the application flash is not the Atmel
    H'1F/H'A4 part its page programmer is written for. That was already
    known about the machine -- it is why burnapp uses 'PB' -- and 'M' is
    still the only command in this ROM that writes fewer bytes than a whole
    page.

    There is no way round it that does not go through flash. The boot ROM
    has five indirect jumps and not one reads an address out of RAM. So the
    four bytes cost a 64K sector, and this is the command that pays it,
    once, with the sector rebuilt from a dump of the same machine.
    """


    def sector(self, door=0x2003A4, boot=0x200200):
        """A 64K app sector: an entry table, then code all the way out.

        Full of content on purpose. A sector that were mostly H'FF would
        read the same whether 256 pages went back or one did, and the whole
        point of this command is that it has to be all of them.
        """
        head = struct.pack(">II", boot, door)
        return head + body(5, 0x10000 - len(head))

    def amd_part(self, m):
        """Bank H'20 as the bench found it: H'04 H'AD, which the ROM makes
        code H'08. Not the A4 part, so 'M' refuses the bank; in the 6-to-9
        range, so 'PB' sends it to download_stream_amd, which erases a 64K
        sector at a bank boundary and polls nothing between bytes."""
        m.sewing.devices[0x20] = (0x04, 0xAD)

    def holding(self, m, sector):
        """The machine holding what the dump says it holds."""
        for i, b in enumerate(sector):
            m.sewing.mem.fixed[APP_FIRST + i] = b

    def longword(self, m, addr):
        return struct.unpack(
            ">I", bytes(m.sewing.mem[addr + i] for i in range(4)))[0]

    def test_the_sector_is_rewritten_with_the_door_pointing_at_ram(self):
        """The whole of it: erase, 256 pages back, four bytes different."""
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        self.ok(self.run_tool(m, "openentry", path, "--yes", "-w", "20"))
        self.assertEqual(self.longword(m, 0x200004), flashtool.LOADER_ADDR,
                         "H'200004 should point at the loader")
        self.assertEqual(self.longword(m, 0x200000), 0x200200,
                         "the longword the machine boots from must not move")
        # The erase took the whole 64K, so every byte of it had to be sent
        # back -- including the last, which a one-page download would have
        # left as H'FF.
        want = flashtool.entry_patched(sector, flashtool.LOADER_ADDR)
        got = bytes(m.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        self.assertEqual(got, want, "the sector should be back as it was, "
                                    "bar the four bytes")
        self.assertEqual(len(m.sewing.pages), 0x10000,
                         "all 256 pages should have been sent")
        self.assertEqual(m.sewing.page_base, APP_FIRST)
        self.assertEqual(m.resets, 1)

    def test_it_says_the_door_stays_open(self):
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", path, "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("H'04 H'AD", said)
        self.assertIn("the door is open and stays open", said)
        self.assertIn("H'200000", said, "and why leaving it is harmless")
        self.assertIn("H'101000", said)

    def test_a_dump_that_is_not_this_machine_is_refused_on_the_sum(self):
        """The guard that matters most: the sector is programmed back from
        the file, so the file has to be this machine's. One 'L' says.
        """
        sector = self.sector()
        other = self.sector(boot=0x201111)      # a different machine's
        path = self.write_dump("dump.bin", dump_with(app=other))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", path, "--yes",
                                        "-w", "20"))
        self.assertIn("matches neither", said)
        self.assertIn("Nothing was written", said)
        self.assertIn("Leave FILE off altogether", said)
        self.assertEqual(self.longword(m, 0x200000), 0x200200,
                         "nothing should have been touched")
        self.assertEqual(len(m.sewing.pages), 0)

    def test_the_a4_part_does_not_need_a_sector_erased(self):
        """Bank H'20 answering H'1F/H'A4 means 'M' writes the four bytes and
        burndata does it itself; erasing 64K would be gratuitous."""
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.holding(m, sector)                 # devices[0x20] stays A4
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", path, "--yes",
                                        "-w", "20"))
        self.assertIn("burndata", said)
        self.assertIn("no sector needs erasing", said)
        self.assertEqual(len(m.sewing.pages), 0)

    def test_a_bank_pb_cannot_write_has_no_door_at_all(self):
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        del m.sewing.devices[0x20]
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", path, "--yes",
                                        "-w", "20"))
        self.assertIn("no way to point H'200004 anywhere", said)
        self.assertIn("cannot be reached on this machine", said)
        self.assertEqual(len(m.sewing.pages), 0)

    def test_a_machine_whose_door_is_already_open_writes_nothing(self):
        """Run twice and the second one is a sum and a read, no erase. The
        sector is already this dump with the four bytes changed, and
        erasing it again to arrive at the same place would be gratuitous.
        """
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, flashtool.entry_patched(sector,
                                                flashtool.LOADER_ADDR))
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", path, "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("the door is open and there is nothing to write", said)
        self.assertIn("H'101000", said)
        self.assertEqual(len(m.sewing.pages), 0, "no page should be sent")
        self.assertEqual(m.resets, 1)

    def test_a_sector_matching_neither_needs_retry_and_says_so(self):
        """The hole the sum guard would otherwise leave: a write that failed
        part way leaves the sector matching neither the dump nor the dump
        patched, which is exactly when it most needs writing again.
        """
        sector = self.sector()
        half = bytearray(flashtool.entry_patched(sector,
                                                 flashtool.LOADER_ADDR))
        half[0x8000:] = b"\xFF" * (0x10000 - 0x8000)   # erased, not written
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, bytes(half))
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", path, "--yes",
                                        "-w", "20"))
        self.assertIn("matches neither", said)
        self.assertIn("--retry is for that one case", said)
        self.assertEqual(len(m.sewing.pages), 0)

        # And with --retry it goes in, and the sector comes good.
        m2 = self.machine(powered=False)
        self.amd_part(m2)
        self.holding(m2, bytes(half))
        self.power_cycle_shortly(m2)
        r = self.run_tool(m2, "openentry", path, "--retry", "--yes",
                          "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("--retry says to write it anyway", said)
        want = flashtool.entry_patched(sector, flashtool.LOADER_ADDR)
        got = bytes(m2.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        self.assertEqual(got, want)

    def test_it_runs_at_19200_unless_told_otherwise(self):
        """The 'PB' path for this part polls nothing between bytes, and this
        is the sector the machine boots from, so the rate is the cautious
        one by default rather than the fastest.
        """
        sector = self.sector()
        path = self.write_dump("dump.bin", dump_with(app=sector))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", path, "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("staying at 19200", said)
        self.assertIn("the rate the boot ROM comes up at", said)
        self.assertIn("polls the device nothing in", said)
        # 19200 is DEFAULT_RATE, so there is no rate change to go wrong.
        self.assertNotIn("could not move to", said)

    # ---- with no FILE at all, which is how it is meant to be run --------

    def test_with_no_file_the_sector_is_read_off_the_machine(self):
        """The usual way round, and the one the bench forced.

        `openentry v1machineimage.bin` was refused on the sum: the machine's
        bank H'20 summed to H'005BCACA and the dump to H'0058B782. The dump
        was taken before the machine was burned, so it is not what the
        machine holds, and the guard was right.

        But the sector that has to go back is the machine's own sector with
        four bytes changed, and the machine can be read. The dump was only
        ever a proxy for it. So with no FILE the 64K is read back, checked
        against the ROM's own sum over the same range, patched, and
        programmed -- and no file can be the wrong one because no file is
        involved.
        """
        sector = self.sector(door=0x2003A4, boot=0x200200)
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("reading H'200000", said)
        self.assertIn("256 pages", said)
        self.assertIn("the machine's own sector", said)
        want = flashtool.entry_patched(sector, flashtool.LOADER_ADDR)
        got = bytes(m.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        self.assertEqual(got, want)
        self.assertEqual(self.longword(m, 0x200004), flashtool.LOADER_ADDR)
        self.assertEqual(self.longword(m, 0x200000), 0x200200,
                         "the longword the machine boots from must not move")
        self.assertEqual(len(m.sewing.pages), 0x10000,
                         "all 256 pages should have gone back")
        self.assertEqual(m.resets, 1)

    def test_the_sector_is_saved_before_the_erase_and_loads_again(self):
        """Where the machine's own sector lives while the write happens.

        With no FILE it is read into this process and nowhere else. Between
        the erase and the last page the machine holds neither the old sector
        nor the new one, so if the process ended there the only copy of the
        application would end with it. It goes to a file first, and that
        file has to be one this same command will take back.
        """
        sector = self.sector()
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)

        # The order is the point: the file has to be there before the erase,
        # not merely by the time the run ends.
        at_erase = []
        erase = m.sewing.erase_sector

        def watched(addr):
            at_erase.append(sorted(f for f in os.listdir(self.dir)
                                   if f.startswith("bank20-before-")))
            return erase(addr)

        m.sewing.erase_sector = watched
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        kept = [f for f in os.listdir(self.dir)
                if f.startswith("bank20-before-openentry-")]
        self.assertEqual(len(kept), 1, "the sector should have been saved")
        path = os.path.join(self.dir, kept[0])
        self.assertIn(kept[0], said, "and the run should say where")
        with open(path, "rb") as f:
            saved = f.read()
        self.assertEqual(saved, sector,
                         "what was saved is what the machine held")
        self.assertEqual(at_erase, [kept],
                         "the file should already exist when the erase runs")

        # And it loads again. By now the machine differs from it by the four
        # bytes this run wrote, which is what --retry is for -- and what the
        # file then says is that there is nothing left to do.
        before = len(m.sewing.pages)
        # Its own power cycle: the first run restarted the machine, and
        # waiting to catch that announce rather than a fresh one is a race.
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", path, "--retry", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("the door is open", said)
        self.assertEqual(len(m.sewing.pages), before,
                         "and nothing is written a second time")
        self.assertEqual(self.longword(m, 0x200004), flashtool.LOADER_ADDR)

    def test_a_dump_of_the_wrong_size_says_both_sizes_it_takes(self):
        path = self.write_dump("half.bin", b"\xFF" * 0x8000)
        said = self.fails(self.run_tool(None, "openentry", path))
        self.assertIn("65536", said)
        self.assertIn("16777216", said)

    def test_the_prompt_says_the_sector_is_the_machines_own(self):
        """What is being written is worth being exact about in the one
        question asked before 64K of the boot sector is erased."""
        sector = self.sector()
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", "-w", "20"))
        self.assertIn("the machine's own sector", said)
        self.assertIn("read back a moment ago", said)
        self.assertIn("needs confirming", said)
        self.assertEqual(len(m.sewing.pages), 0,
                         "an unanswered question writes nothing")

    def test_a_read_the_rom_sum_contradicts_writes_nothing(self):
        """A link error the read itself cannot see.

        The pages come back over a serial line with no check of its own
        beyond the ROM's 'O'. A byte that arrives wrong arrives silently,
        and the sector would then be programmed back with that byte in it
        -- which, over the application, is worse than not running at all.
        So the ROM sums the same range internally and the two have to
        agree. Here one byte of one page comes back flipped.
        """
        sector = self.sector()
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        m.sewing.lie_at = APP_FIRST + 0x4007
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "openentry", "--yes", "-w", "20"))
        self.assertIn("came back over the link sum to", said)
        self.assertIn("not to be trusted", said)
        self.assertIn("--usebaud=19", said)
        self.assertEqual(len(m.sewing.pages), 0,
                         "nothing should have been programmed")
        got = bytes(m.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        self.assertEqual(got, sector, "and nothing should have moved")

    def test_with_no_file_an_open_door_is_found_by_reading_it(self):
        sector = self.sector(door=flashtool.LOADER_ADDR)
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        self.power_cycle_shortly(m)
        r = self.run_tool(m, "openentry", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("already reads H'101000", said)
        self.assertIn("nothing to write", said)
        self.assertEqual(len(m.sewing.pages), 0)
        self.assertEqual(m.resets, 1)

    def test_a_dump_that_already_names_the_loader_has_nothing_to_do(self):
        sector = self.sector(door=flashtool.LOADER_ADDR)
        path = self.write_dump("dump.bin", dump_with(app=sector))
        said = self.fails(self.run_tool(None, "openentry", path, "--yes"))
        self.assertIn("nothing to change", said)
        self.assertIn("burndata", said)

    def test_an_open_door_means_the_burn_writes_no_flash_to_reach_it(self):
        """What openentry is for. The data flash is written through the
        loader with bank H'20 never touched: no 'M', no page download, and
        the entry table byte for byte as it was.
        """
        want = body(2, 0x200)
        sector = self.sector(door=flashtool.LOADER_ADDR)
        path = self.write_dump("source.bin", dump_with(app=sector, data=want))
        m = self.machine(powered=False)
        self.amd_part(m)                # 'M' would refuse this bank
        self.holding(m, sector)
        del m.sewing.devices[0x50]      # the data flash answers nothing
        self.power_cycle_shortly(m)
        before = bytes(m.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        r = self.run_tool(m, "burndata", path, "--trim", "--yes", "-w", "20")
        said = self.ok(r) + r.stderr.decode()
        self.assertIn("already points at H'101000", said)
        self.assertIn("no flash is written to reach the loader", said)
        self.assertNotIn("pointing H'200004 at the loader", said)
        self.assertNotIn("putting H'200004 back", said)
        # The data flash went in through the loader.
        self.assertEqual(m.sewing.records[0][0], DATA_FIRST)
        self.assertEqual(bytes(m.sewing.mem[DATA_FIRST + i]
                               for i in range(len(want))), want)
        # And bank H'20 was not written at all.
        after = bytes(m.sewing.mem[APP_FIRST + i] for i in range(0x10000))
        self.assertEqual(after, before, "no byte of bank H'20 should move")
        self.assertEqual(len(m.sewing.pages), 0, "no page download happened")

    def test_a_door_open_at_another_address_says_which(self):
        """The loader has to be where 'G' will jump, so a door pointing
        somewhere else in RAM is a mismatch to be named, not worked around.
        """
        sector = self.sector(door=0x105000)
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.amd_part(m)
        self.holding(m, sector)
        del m.sewing.devices[0x50]
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("H'105000", said)
        self.assertIn("--loader-addr 105000", said)
        self.assertIn("Nothing has been written", said)
        self.assertEqual(len(m.sewing.records), 0)

    def test_the_shut_door_names_openentry_as_the_way_through(self):
        path = self.write_dump("source.bin", dump_with(data=body(2, 0x100)))
        m = self.machine(powered=False)
        self.amd_part(m)
        del m.sewing.devices[0x50]
        self.power_cycle_shortly(m)
        said = self.fails(self.run_tool(m, "burndata", path, "--trim",
                                        "--yes", "-w", "20"))
        self.assertIn("openentry", said)
        self.assertIn("five indirect jumps", said)
        self.assertIn("paid once", said)
        self.assertNotIn("writing the 194-byte loader", said)


if __name__ == "__main__":
    unittest.main(verbosity=2)
