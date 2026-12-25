#!/usr/bin/env python3
"""Tests for bernina180sendpattern, against a machine that is not there.

The far end is a small model of the machine's half of the xystitch protocol,
applicationv5/xystitch_protocol.md, on a pty. It counts every stitch it is
told to make, so a block that is lost, or an answer that is, shows up as a
stitch too few or too many. It can be told to lose or spoil messages.

What this does not prove is that the model and the firmware agree. That is
tested by running this same tool against the firmware in the paired
simulator.

    python3 bernina_artista180/test_bernina180sendpattern.py
"""

import importlib.util
import os
import pty
import random
import select
import struct
import subprocess
import tempfile
import threading
import time
import tty
import unittest
from importlib.machinery import SourceFileLoader

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "bernina180sendpattern")

_loader = SourceFileLoader("sendpattern", TOOL)
_loader_spec = importlib.util.spec_from_loader("sendpattern", _loader)
tool = importlib.util.module_from_spec(_loader_spec)
_loader.exec_module(tool)


EXAMPLE = "010fc104d013ffc00f03f8800034d4"


def pair(x, y):
    return bytes((x & 0xFF, y & 0xFF))


class Unpacked(object):
    """Takes `stitches' apart, written from the protocol's description and
    not from the sender."""

    def __init__(self):
        self.steps = {"x": [0, 0], "y": [0, 0]}
        self.mean = {"x": 64, "y": 64}

    def take(self, count, data):
        value, left = int.from_bytes(data, "big"), 8 * len(data)

        def bit():
            nonlocal left
            left -= 1
            assert left >= 0
            return value >> left & 1

        out = []
        for _ in range(count):
            step = []
            for axis in "xy":
                k, m = 0, self.mean[axis] // 16
                while m:
                    k, m = k + 1, m // 2
                v = 0
                while v < 12 and bit():
                    v += 1
                if v == 12:
                    k, v = 16, 0
                for _ in range(k):
                    v = 2 * v + bit()
                self.mean[axis] += min(v, 255) - self.mean[axis] // 8
                step.append(self.steps[axis][-2] +
                            (-(v + 1) // 2 if v % 2 else v // 2))
                self.steps[axis].append(step[-1])
            out.append(tuple(step))
        assert left < 8 and value & (1 << left) - 1 == 0
        return out


class Machine(threading.Thread):
    """The machine's half. [lose_blocks] and [lose_acks] are the turns, from
    0, of the blocks not heard and the received-acks not sent; [spoil] those
    of the blocks heard wrong.

    With [flow] it is V5.03: it lays down what comes and sews nothing until a
    `stop' or `finish' has to wait for it. A sender that waited for a thread's
    blocks to be sewn would be caught by the enquiries: [asked] counts them."""

    def __init__(self, lose_blocks=(), lose_acks=(), lose_dones=(), spoil=(),
                 abort_at=None, refuse_start=None, old=False, busy=0,
                 hoop=(1550, 2000), flow=True, slow=0, packs=False):
        super().__init__(daemon=True)
        self.master, self.slave = pty.openpty()
        tty.setraw(self.slave)
        tty.setraw(self.master)
        self.name_ = os.ttyname(self.slave)
        self.lose_blocks, self.lose_acks = set(lose_blocks), set(lose_acks)
        self.lose_dones, self.spoil = set(lose_dones), set(spoil)
        self.abort_at, self.refuse_start = abort_at, refuse_start
        self.old, self.hoop, self.busy = old, hoop, busy
        self.sewn, self.stops, self.speeds = [], [], []
        self.finished = False
        self.flow, self.slow, self.packs = flow, slow, packs
        self.unpacked, self.packed = Unpacked(), 0
        self.taken = self.done = self.asked = 0
        self.laid, self.ends, self.halted = [], [], False
        self.session = False
        self.seq = 0
        self.pos = (0, 0)
        self.turn = -1
        self.longest = 0
        self.going = True

    def reply(self, code, body):
        raw = bytes((code, len(body) + 4)) + body
        os.write(self.master, raw + struct.pack(">H", tool.crc16(raw)))

    def run(self):
        buf = b""
        while self.going:
            ready, _, _ = select.select([self.master], [], [], 0.05)
            if not ready:
                continue
            try:
                buf += os.read(self.master, 4096)
            except OSError:
                return
            if self.old:
                os.write(self.master, b"Q" * len(buf))
                buf = b""
                continue
            while len(buf) >= 2 and len(buf) >= buf[1]:
                block, buf = buf[:buf[1]], buf[buf[1]:]
                self.block(block)

    def ack(self, code, room):
        n = self.taken if code == tool.RPL_ACK else self.done
        self.reply(code, struct.pack(">BBH", n & 0xFF, room, self.done & 0xFFFF))

    def sew(self):
        """What is laid down, and a done for each block of it."""
        for i, (cmd, at) in enumerate(self.laid + [(None, None)]):
            while self.ends and self.ends[0][0] <= i:
                self.done += 1
                if self.ends.pop(0)[1] not in self.lose_dones:
                    self.ack(tool.RPL_DONE, 0)
            if cmd == tool.CMD_STITCH:
                self.sewn.append(at)
                if self.abort_at == len(self.sewn):
                    self.session = False
                    self.reply(tool.RPL_STATUS, b"\1Stopped at the machine")
                    return
            elif cmd == tool.CMD_SETSPEED:
                self.speeds.append(at)
        self.laid = []
        time.sleep(self.slow)

    def lay(self, b):
        """A block taken the way V5.03 does."""
        if b[2] == tool.CMD_START:
            self.taken = self.done = 0
            self.laid, self.ends, self.pos = [], [], (0, 0)
            self.session = True
        else:
            if not self.session:
                self.reply(tool.RPL_STATUS, b"\1No session: send start first")
                return
            self.taken += 1
        if b[2] != tool.CMD_STITCHES:
            self.unpacked = Unpacked()
        waits = b[2] in (tool.CMD_STOP, tool.CMD_FINISH, tool.CMD_START)
        if self.turn not in self.lose_acks:
            self.ack(tool.RPL_ACK, 0 if waits else 1)
        i, cmds = 0, b[2:-2]
        if b[2] == tool.CMD_STITCHES:
            assert b[0] == 1
            self.packed += 1
            for dx, dy in self.unpacked.take(cmds[1], cmds[2:]):
                self.pos = self.pos[0] + dx, self.pos[1] + dy
                assert abs(self.pos[0]) <= self.hoop[0] // 2
                assert abs(self.pos[1]) <= self.hoop[1] // 2
                self.laid.append((tool.CMD_STITCH, self.pos))
            i = len(cmds)
        while i < len(cmds):
            c = cmds[i]
            args = cmds[i + 1:i + 1 + (c & 15)]
            i += 1 + (c & 15)
            if c == tool.CMD_START:
                if self.refuse_start:
                    self.session = False
                    self.reply(tool.RPL_STATUS,
                               b"\1" + self.refuse_start.encode())
                elif self.turn not in self.lose_dones:
                    self.reply(tool.RPL_DONE,
                               struct.pack(">BBHH", 0, 7, *self.hoop))
                return
            elif c == tool.CMD_MOVEXY:
                self.pos = struct.unpack(">hh", args)
                assert abs(self.pos[0]) <= self.hoop[0] // 2
                assert abs(self.pos[1]) <= self.hoop[1] // 2
            elif c == tool.CMD_STITCH:
                self.laid.append((c, self.pos))
            elif c == tool.CMD_SETSPEED:
                self.laid.append((c, args[0]))
            else:
                assert len(cmds) == 1 + (c & 15), "the senders send it alone"
                self.sew()
                if not self.session:
                    return
                self.done += 1
                if c == tool.CMD_STOP:
                    self.stops.append((args[0], args[1], len(self.sewn)))
                    self.done -= 1
                    self.reply(tool.RPL_STATUS, b"\0Change the thread")
                    self.ack(tool.RPL_ACK, 1)
                    self.done += 1
                else:
                    self.finished = True
                    self.session = False
                if self.turn not in self.lose_dones:
                    self.ack(tool.RPL_DONE, 1 if self.session else 0)
                return
        self.ends.append((len(self.laid), self.turn))

    def block(self, b):
        assert struct.unpack(">H", b[-2:])[0] == tool.crc16(b[:-2])
        self.longest = max(self.longest, len(b))
        if self.flow:
            if b[0] == 0:
                self.asked += 1
                if self.session:
                    self.ack(tool.RPL_ACK if self.taken != self.done
                             else tool.RPL_DONE, 1)
                return
            if b[2] == tool.CMD_HALT:
                self.halted = self.halted or self.session
                self.reply(tool.RPL_STATUS,
                           b"\1Stopped by the computer" if self.session
                           else b"\1No session: send start first")
                self.session = False
                return
            if b[2] == tool.CMD_STITCHES and not (self.packs and b[3]):
                self.reply(tool.RPL_NACK, bytes((4 if self.packs else 3,
                                                 self.taken & 255)))
                return
        if b[0] == 0:                                   # an enquiry
            if self.session:
                self.reply(tool.RPL_DONE, bytes((self.seq,)))
            return
        self.turn += 1
        if self.turn in self.lose_blocks:
            return
        if self.turn in self.spoil:
            self.reply(tool.RPL_NACK,
                       bytes((2, (self.taken if self.flow else self.seq) & 255)))
            return
        if self.busy:
            self.busy -= 1
            self.reply(tool.RPL_NACK, bytes((
                tool.NACK_BUSY, (self.taken if self.flow else self.seq) & 255)))
            return
        if self.flow:
            self.lay(b)
            return
        if b[2] == tool.CMD_START:
            self.seq, self.session, self.pos = 0, True, (0, 0)
        else:
            if not self.session:
                self.reply(tool.RPL_STATUS, b"\1No session: send start first")
                return
            self.seq = (self.seq + 1) & 0xFF
        if self.turn not in self.lose_acks:
            self.reply(tool.RPL_ACK, bytes((self.seq,)))
        self.carry_out(b[0], b[2:-2])

    def carry_out(self, count, cmds):
        i = 0
        done = bytes((self.seq,))
        for _ in range(count):
            c = cmds[i]
            args = cmds[i + 1:i + 1 + (c & 15)]
            i += 1 + (c & 15)
            if c == tool.CMD_START:
                if self.refuse_start:
                    self.session = False
                    self.reply(tool.RPL_STATUS,
                               b"\1" + self.refuse_start.encode())
                    return
                done += bytes((7,)) + struct.pack(">HH", *self.hoop)
            elif c == tool.CMD_MOVEXY:
                self.pos = struct.unpack(">hh", args)
                assert abs(self.pos[0]) <= self.hoop[0] // 2
                assert abs(self.pos[1]) <= self.hoop[1] // 2
            elif c == tool.CMD_STITCH:
                self.sewn.append(self.pos)
                if self.abort_at == len(self.sewn):
                    self.session = False
                    self.reply(tool.RPL_STATUS, b"\1Stopped at the machine")
                    return
            elif c == tool.CMD_SETSPEED:
                self.speeds.append(args[0])
            elif c == tool.CMD_STOP:
                self.stops.append((args[0], args[1], len(self.sewn)))
                self.reply(tool.RPL_STATUS, b"\0Change the thread")
            elif c == tool.CMD_FINISH:
                assert count == 1
                self.finished = True
                self.session = False
            else:
                raise AssertionError("command %02X" % c)
        assert i == len(cmds)
        if self.turn not in self.lose_dones:
            self.reply(tool.RPL_DONE, done)

    def close(self):
        self.going = False
        self.join(2)
        os.close(self.master)
        os.close(self.slave)


class Files(unittest.TestCase):
    def test_exp(self):
        data = (pair(10, 20) + pair(-5, 0) + b"\x80\x04" + pair(100, -100)
                + pair(1, 1) + b"\x80\x01" + pair(0, 0) + pair(7, 7)
                + b"\x80\x80" + pair(0, 0))
        p = tool.read_exp(data)
        self.assertEqual(p.threads, [[(10, 20), (5, 20), (106, -79)],
                                     [(113, -72)]])

    def test_exp_control_straight_after_control(self):
        data = pair(1, 0) + b"\x80\x01" + b"\x80\x04" + pair(50, 0) + pair(1, 0)
        self.assertEqual(tool.read_exp(data).threads, [[(1, 0)], [(52, 0)]])

    def test_exp_machine_end_mark(self):
        data = pair(1, 0) + b"\x80\x81" + pair(99, 99)
        self.assertEqual(tool.read_exp(data).threads, [[(1, 0)]])

    def test_exp_empty_threads_are_dropped(self):
        data = b"\x80\x01" + pair(0, 0) + pair(3, 4) + b"\x80\x01" + pair(0, 0)
        self.assertEqual(tool.read_exp(data).threads, [[(3, 4)]])

    def test_exp_rejects_rubbish(self):
        with self.assertRaises(tool.ToolError):
            tool.read_exp(b"\x80\x33\x00\x00")
        with self.assertRaises(tool.ToolError):
            tool.read_exp(b"")

    def pes(self, stitches):
        pec_at = 40
        head = b"#PES0001" + struct.pack("<I", pec_at)
        return (head.ljust(pec_at, b"\0") + b"LA:test".ljust(532, b" ")
                + stitches)

    def test_pes(self):
        data = self.pes(b"\x0A\x14"                 # +10, +20 (down)
                        b"\x7B\x00"                 # -5, 0
                        b"\x90\x64\x8F\x9C"         # a jump: +100, -100
                        b"\x01\x01"
                        b"\xFE\xB0\x02"             # a change of thread
                        b"\x80\x50\x8F\xB0"         # long form: +80, -80
                        b"\xFF\x00")
        self.assertEqual(tool.read_pes(data).threads,
                         [[(10, -20), (5, -20), (106, 79)], [(186, 159)]])

    def test_pes_rejects(self):
        for data in (b"hello", b"#PES0001" + struct.pack("<I", 900),
                     self.pes(b"\x0A"), self.pes(b"\x80")):
            with self.assertRaises(tool.ToolError):
                tool.read_pes(data)

    def test_centred(self):
        p = tool.Pattern([[(100, 100), (300, 141)]]).placed(5, -5)
        self.assertEqual(p.bounds(), (-95, -25, 105, 16))


class Blocks(unittest.TestCase):
    def test_crc(self):
        self.assertEqual(tool.crc16(b"123456789"), 0x29B1)

    def test_documented_bytes(self):
        for cmds, want in (([b"\x10"], "0105101668"), ([], "00045d8b"),
                           ([tool.cmd_stop(1, 2)], "0107520102c9ad"),
                           ([b"\x60"], "01056068ff")):
            self.assertEqual(tool.make_block(cmds).hex(), want)

    def test_full_blocks(self):
        blocks = list(tool.thread_blocks([(i, -i) for i in range(100)]))
        self.assertEqual([n for _, n in blocks], [41, 41, 18])
        self.assertTrue(all(len(b) <= 255 and b[1] == len(b)
                            for b, _ in blocks))

    def test_packed(self):
        # The example in the protocol's description.
        (block, n), = tool.packed_blocks(
            [(10, 0), (12, 30), (22, 1), (24, 31)], (0, 0))
        self.assertEqual((n, block.hex()), (4, EXAMPLE))
        rnd = random.Random(5)
        for how in range(40):
            x, y, stitches = 0, 0, []
            far = rnd.choice((0, 1, 6, 40, 4000))
            for i in range(rnd.choice((1, 2, 255, 256, 900))):
                x = max(-2000, min(2000, x + rnd.randint(-far, far) +
                                   (30 if i % 2 else -30)))
                y = max(-2000, min(2000, y + rnd.randint(-far, far)))
                stitches.append((x, y))
            at, got, unpacked = (0, 0), [], Unpacked()
            for block, n in tool.packed_blocks(stitches, at):
                self.assertLessEqual(len(block), 255)
                self.assertEqual((block[0], block[1], block[3]),
                                 (1, len(block), n))
                for dx, dy in unpacked.take(n, block[4:-2]):
                    at = at[0] + dx, at[1] + dy
                    got.append(at)
            self.assertEqual(got, stitches)

    def test_no_stitch_lost_to_the_first_command(self):
        for n in (40, 41, 42, 82, 83):
            blocks = list(tool.thread_blocks([(0, 0)] * n,
                                             [tool.cmd_setspeed(9)]))
            self.assertEqual(sum(c for _, c in blocks), n)
            self.assertTrue(all(len(b) <= 255 for b, _ in blocks))


class Jobs(unittest.TestCase):
    threads = [[(i * 10 - 250, (i % 7) * 5) for i in range(60)],
               [(i * 3, -100 + i) for i in range(45)]]

    def setUp(self):
        tool.Link.ACK_TIMEOUT = 0.3
        tool.Link.ASK_EVERY = 0.3
        tool.Link.STRAGGLER = 0.1
        tool.Link.BUSY_AGAIN = 0.05
        tool.Link.BUSY_TIMEOUT = 20.0
        self.said = []
        self.was, tool.say = tool.say, self.said.append

    def tearDown(self):
        tool.say = self.was

    def job(self, speed=70, **how):
        machine = Machine(**how)
        machine.start()
        port = tool.SerialPort(machine.name_, 19200)
        try:
            tool.sew(tool.Link(port), tool.Pattern(self.threads), speed)
        finally:
            port.close()
            time.sleep(0.05)
            machine.close()
            self.machine = machine
        return machine

    def assertSewn(self, m):
        self.assertEqual(m.sewn, self.threads[0] + self.threads[1])
        self.assertEqual(m.stops, [(1, 2, 0), (2, 2, 60)])
        self.assertTrue(m.finished)

    def test_plain(self):
        for flow in (True, False):
            m = self.job(flow=flow)
            self.assertSewn(m)
            self.assertEqual(m.speeds, [70])
            self.assertLessEqual(m.longest, 255)
            self.assertIn("  105 of 105 stitches", self.said)

    def test_a_thread_is_sent_without_waiting_for_it_to_be_sewn(self):
        # The machine sews none of it until what follows has come, so waiting
        # would show as an enquiry.
        self.threads = [[(i % 500, 0) for i in range(41 * 5)], [(1, 1)]]
        m = self.job()
        self.assertEqual(m.sewn, self.threads[0] + self.threads[1])
        self.assertEqual(m.asked, 0)

    def test_dones_that_come_while_a_block_is_lost(self):
        # A done for an old block is not the answer to "did you get this one".
        m = self.job(slow=0.35, lose_acks=[4], lose_blocks=[5])
        self.assertSewn(m)

    def test_packed_stitches(self):
        m = self.job(packs=True)
        self.assertSewn(m)
        self.assertEqual(m.speeds, [70])
        self.assertEqual(m.packed, 2)
        self.threads = [[(i % 700 - 350, (i % 2) * 40) for i in range(3000)],
                        [(-775, -1000), (775, 1000), (775, 1000)]]
        m = self.job(packs=True, lose_blocks=[4], lose_acks=[6], spoil=[8])
        self.assertEqual(m.sewn, self.threads[0] + self.threads[1])
        self.assertLess(m.taken, 20)

    def test_every_single_loss_of_packed_ones(self):
        for how in ("lose_blocks", "lose_acks", "lose_dones", "spoil"):
            for turn in range(8):
                with self.subTest(how=how, turn=turn):
                    self.assertSewn(self.job(packs=True, **{how: [turn]}))

    def test_every_single_loss(self):
        for how in ("lose_blocks", "lose_acks", "lose_dones", "spoil"):
            for turn in range(8):
                for flow in (True, False):
                    with self.subTest(how=how, turn=turn, flow=flow):
                        self.assertSewn(self.job(flow=flow, **{how: [turn]}))

    def test_finish_with_no_answer_at_all(self):
        self.assertSewn(self.job(lose_acks=[7], lose_dones=[7]))

    def test_many_losses(self):
        self.assertSewn(self.job(lose_blocks=[2, 3], spoil=[4, 6],
                                 lose_acks=[5, 8], lose_dones=[7]))

    def test_more_than_256_blocks(self):
        self.threads = [[(i % 500, 0) for i in range(41 * 270)], [(1, 1)]]
        for flow in (True, False):
            m = self.job(flow=flow)
            self.assertEqual(len(m.sewn), 41 * 270 + 1)

    def test_refused_start(self):
        with self.assertRaisesRegex(tool.Aborted, "No hoop is attached"):
            self.job(refuse_start="No hoop is attached")
        self.assertEqual(self.machine.sewn, [])

    def test_abort_while_sewing(self):
        with self.assertRaisesRegex(tool.Aborted, "Stopped at the machine"):
            self.job(abort_at=50)
        self.assertEqual(len(self.machine.sewn), 50)

    def test_interrupted(self):
        # Ctrl-C with the machine waiting for the second thread.
        for flow in (True, False):
            waits = []

            def wait(text, waits=waits):
                waits.append(text)
                if len(waits) == 2:
                    raise KeyboardInterrupt

            was, tool.Progress.line = tool.Progress.line, \
                lambda self, text: wait(text) if text.startswith("Change") \
                else tool.say(text)
            try:
                with self.assertRaisesRegex(tool.ToolError,
                                            "stopped after 60 of 105"):
                    self.job(flow=flow)
            finally:
                tool.Progress.line = was
            self.assertEqual(self.machine.halted, flow)
            self.assertEqual(self.machine.finished, not flow)
            self.assertEqual(len(self.machine.sewn), 60)

    def test_hoop_too_small(self):
        with self.assertRaisesRegex(tool.ToolError, "does not fit"):
            self.job(hoop=(400, 400))
        self.assertEqual(self.machine.sewn, [])
        self.assertTrue(self.machine.halted)

    def test_busy_with_the_last_job(self):
        # The last job broke off in its first block, so `busy' comes with the
        # number that this job's `start' will have.
        self.assertSewn(self.job(busy=9))

    def test_busy_for_ever(self):
        tool.Link.BUSY_TIMEOUT = 0.5
        with self.assertRaisesRegex(tool.ToolError, "still busy"):
            self.job(busy=999)

    def test_old_firmware(self):
        with self.assertRaisesRegex(tool.ToolError, "V5.02"):
            self.job(old=True)

    def test_nobody_there(self):
        with self.assertRaisesRegex(tool.ToolError, "no answer"):
            self.job(lose_blocks=range(99))


class Memory(threading.Thread):
    """The boot ROM's end of the old protocol, as much as --state uses. The
    last echo and the answer go out together, as they do from a real one."""

    def __init__(self, mem, deaf=0):
        super().__init__(daemon=True)
        self.master, self.slave = pty.openpty()
        tty.setraw(self.slave)
        tty.setraw(self.master)
        self.name_ = os.ttyname(self.slave)
        self.mem, self.deaf = mem, deaf
        self.heard = b""
        self.going = True

    def run(self):
        word = b""
        while self.going:
            ready, _, _ = select.select([self.master], [], [], 0.05)
            if not ready:
                continue
            try:
                got = os.read(self.master, 64)
            except OSError:
                return
            for i in range(len(got)):
                ch = got[i:i + 1]
                self.heard += ch
                if self.deaf:                   # a session still has the port
                    self.deaf -= 1
                    continue
                word = ch if ch == b"R" else word + ch
                out = ch
                if len(word) == 7 and word[:1] == b"R":
                    at = int(word[1:], 16)
                    out += "".join("%02X" % self.mem.get(at + k, 0)
                                   for k in range(32)).encode() + b"O"
                    word = b""
                os.write(self.master, out)

    def close(self):
        self.going = False
        self.join(2)
        os.close(self.master)
        os.close(self.slave)


class State(unittest.TestCase):
    def look(self, put, deaf=0):
        mem = {}
        for at, data in put.items():
            for i, b in enumerate(data):
                mem[at + i] = b
        m = Memory(mem, deaf)
        m.start()
        port = tool.SerialPort(m.name_, 19200)
        said = []
        try:
            tool.show_state(tool.Peek(port), said.append)
        finally:
            port.close()
            time.sleep(0.05)
            m.close()
        self.assertLessEqual(set(m.heard), set(b"RF?0123456789ABCDEF"))
        return "\n".join(said)

    GOOD = {0x200100: b"NMMV05.02\0", 0x104C90: b"V01.48\0",
            0x0E3C00: b"\x58\x59", 0x0E3C1C: b"\x07",
            0x0E3C20: b"\x06\x0E\x07\xD0", 0x114D78: b"\x04"}

    def test_a_good_one(self):
        text = self.look(self.GOOD)
        self.assertIn("Application NMMV05.02, module V01.48", text)
        self.assertIn("hoop 7, 155.0 x 200.0 mm", text)
        self.assertIn("-- quiet", text)

    def test_how_far_a_job_got(self):
        old = {**self.GOOD, 0x0E3C11: b"\x0C", 0x0E3C2D: b"\x29\x28"}
        self.assertIn("block 12; module woken 0; hoop placed 0; "
                      "40 of a run of 41 sewn", self.look(old))
        new = {**self.GOOD, 0x200100: b"NMMV05.03\0",
               0x0E3C4C: b"\x0A\x8C\x01\x38", 0x0E3C5A: b"\x00\x44\x00\x0C"}
        self.assertIn("12 of 68 blocks carried out; module woken 0; hoop "
                      "placed 0; 312 of a run of 2700 sewn", self.look(new))

    def test_why_a_job_ended(self):
        text = b"The embroidery module stopped answering\0"
        new = {**self.GOOD, 0x200100: b"NMMV05.04\0", 0x0E3C5F: b"\x03",
               0x0E3C60: b"\x00\x23\xA1\xA6", 0x23A1A6: text}
        shown = self.look(new)
        self.assertIn("It ended with: The embroidery module stopped answering",
                      shown)
        self.assertIn("repeat itself 3 times", shown)
        # One that finished, and firmware that does not keep this.
        self.assertNotIn("It ended", self.look({**new, 0x0E3C60: bytes(4)}))
        new[0x200100] = b"NMMV05.03\0"
        self.assertNotIn("It ended", self.look(new))

    def test_a_stuck_link(self):
        # What the real machine had when its stack ran into the link.
        self.assertIn("receiving FF, errors 0000 -- stuck",
                      self.look({**self.GOOD, 0x11F2B6: b"\xFF"}))

    def test_a_refused_motor(self):
        self.assertIn("started without the button or the foot control down; "
                      "2 start(s)", self.look({**self.GOOD, 0x0E3C3B: b"\x02"}))

    def test_the_motor_log(self):
        one = b"\x01\x00\x21\x01\x04\x17\x02\x30\xB0\x03"
        two = b"\x01\x64\x00\x01\x03\x17\x02\x00\xB0\x08"
        text = self.look({**self.GOOD, 0x0E3C3F: b"\x02\x00",
                          0x0E3000: one + two})
        self.assertIn("+0      pressed brake  mode 1  needle 4  speed 17  "
                      "pulses 02  30 B0 03", text)
        self.assertIn("+100    -       -      mode 1  needle 3", text)
        # Once it has gone round, the oldest is the one about to be written.
        text = self.look({**self.GOOD, 0x0E3C3F: b"\x01\x01",
                          0x0E3000: one + two})
        self.assertLess(text.index("needle 3"), text.index("needle 4"))

    def test_waits_for_the_port(self):
        self.assertIn("-- quiet", self.look(self.GOOD, deaf=2))

    def test_older_application(self):
        self.assertIn("no xystitch protocol",
                      self.look({0x200100: b"NMMV05.01\0"}))


class CommandLine(unittest.TestCase):
    def run_tool(self, *args):
        return subprocess.run([TOOL] + list(args), capture_output=True,
                              text=True, timeout=60)

    def test_dry_run_and_errors(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "a.exp")
            with open(path, "wb") as f:
                f.write(pair(10, 0) + pair(10, 30) + b"\x80\x80\0\0")
            r = self.run_tool(path, "--dry-run")
            self.assertEqual(r.returncode, 0)
            self.assertIn("2 stitches, 1 thread, 1.0 x 3.0 mm", r.stderr)
            self.assertNotEqual(self.run_tool(path, "--speed", "101",
                                              "--dry-run").returncode, 0)
            self.assertEqual(self.run_tool(path + "x").returncode, 1)
        self.assertNotEqual(self.run_tool().returncode, 0)

    def test_whole_job(self):
        m = Machine()
        m.start()
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "a.exp")
            with open(path, "wb") as f:
                f.write(pair(0, 0) + pair(10, 0) * 4)
            r = self.run_tool(path, "-p", m.name_, "--offset", "1.5,-2")
        m.close()
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(m.sewn, [(x + 15, -20) for x in (-20, -10, 0, 10, 20)])
        self.assertTrue(m.finished)


if __name__ == "__main__":
    unittest.main()
