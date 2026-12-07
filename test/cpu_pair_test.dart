// Two CPUs in one process, joined at an SCI channel and run on one clock.
//
// Three things have to hold for a pair to be worth having over the socket
// version, and they are what is tested here: bytes cross, the two clocks
// stay together to within one instruction, and a side that stops takes the
// other with it instead of leaving it to run its timeouts out.
//
// The last of those is also where a pair does harm if it is wrong. A halted
// CPU does not advance its clock, so a catch-up loop that waits for it would
// spin for ever and take the window with it -- which is the one failure mode
// a user could not recover from, and has a test of its own below.

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/cpu_pair.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/sci.dart';

/// The simulator's own demo program: a mix of instruction lengths, so a pair
/// running this against a field of NOPs has to interleave by states rather
/// than by instructions to stay in step.
const List<int> _demo = [
  0x7A, 0x07, 0x00, 0xFF, 0xFF, 0x00, // MOV.L #H'00FFFF00,ER7
  0xF8, 0x00, //                        MOV.B #H'00,R0L
  0xF9, 0x01, //                        MOV.B #H'01,R1L
  0x08, 0x98, //                 loop:  ADD.B R1L,R0L
  0x0A, 0x09, //                        INC.B R1L
  0xA9, 0x0B, //                        CMP.B #H'0B,R1L
  0x46, 0xF8, //                        BNE   loop
  0x40, 0xFE, //                 done:  BRA   done
];

/// A CPU running [_demo] from H'000100.
H8Cpu busyCpu() {
  final cpu = H8Cpu();
  const vector = [0x00, 0x00, 0x01, 0x00];
  for (var i = 0; i < vector.length; i++) {
    cpu.mem.poke(i, vector[i]);
  }
  for (var i = 0; i < _demo.length; i++) {
    cpu.mem.poke(0x000100 + i, _demo[i]);
  }
  cpu.mem.allocate(0xFFFD10);
  cpu.reset();
  return cpu;
}

/// A CPU with nothing in it, which reads its reset vector as zero and runs
/// NOPs from address zero. Cheap, uniform instructions.
H8Cpu idleCpu() => H8Cpu()..reset();

/// Sets a channel up the way the module link is: 8N1, 57,600 baud at
/// 11.0592 MHz, transmitter and receiver both on.
void openChannel(SciChannel ch) {
  ch.smr = 0x00;
  ch.brr = 0x05;
  ch.scr = SciControl.te | SciControl.re;
}

/// Hands a byte to the channel the way firmware does: load TDR, clear TDRE.
void transmit(SciChannel ch, int byte) {
  ch.tdr = byte;
  ch.ssr &= ~SciStatus.tdre;
}

/// Reads whatever the channel has received, the way firmware does.
List<int> received(H8Cpu cpu, SciChannel ch) {
  final got = <int>[];
  while ((ch.ssr & SciStatus.rdrf) != 0) {
    got.add(cpu.readB(ch.rdrAddr));
    cpu.writeB(ch.ssrAddr, 0xFF & ~SciStatus.rdrf);
  }
  return got;
}

void main() {
  group('the wire', () {
    test('a byte transmitted on one side arrives on the other', () {
      final pair = CpuPair.join(leader: idleCpu(), follower: idleCpu());
      openChannel(pair.leader.sci[0]);
      openChannel(pair.follower.sci[0]);

      transmit(pair.leader.sci[0], 0x41);
      pair.runToLeaderCycles(20000);

      expect(received(pair.follower, pair.follower.sci[0]), [0x41]);
      expect(pair.wire.leftToRight, 1);
      expect(pair.wire.rightToLeft, 0);
    });

    test('it carries both ways', () {
      final pair = CpuPair.join(leader: idleCpu(), follower: idleCpu());
      openChannel(pair.leader.sci[0]);
      openChannel(pair.follower.sci[0]);

      transmit(pair.leader.sci[0], 0x4D);
      transmit(pair.follower.sci[0], 0x45);
      pair.runToLeaderCycles(20000);

      expect(received(pair.follower, pair.follower.sci[0]), [0x4D]);
      expect(received(pair.leader, pair.leader.sci[0]), [0x45]);
      expect(pair.wire.bytes, 2);
    });

    test('a whole string crosses in order, paced by the line and not the loop',
        () {
      final pair = CpuPair.join(leader: idleCpu(), follower: idleCpu());
      final tx = pair.leader.sci[0];
      final rx = pair.follower.sci[0];
      openChannel(tx);
      openChannel(rx);

      const message = 'BERNINA';
      final got = <int>[];
      var next = 0;
      // Feed a byte whenever the transmitter is free and read whatever has
      // arrived, which is how both ends of the real link are driven.
      for (var i = 0; i < 400000 && got.length < message.length; i++) {
        if (next < message.length && (tx.ssr & SciStatus.tdre) != 0) {
          transmit(tx, message.codeUnitAt(next++));
        }
        got.addAll(received(pair.follower, rx));
        if (!pair.step()) break;
      }

      expect(String.fromCharCodes(got), message);
      // Seven characters at 1,920 states each, and the pacing is the serial
      // model's rather than this loop's: however fast the host ran, the
      // message cannot have crossed faster than the line carries it.
      //
      // Six character times and not seven, which pins the inaccuracy
      // SciWire documents rather than papering over it. onTransmit fires
      // when the byte is loaded into the shift register, and the receiving
      // channel makes it available as soon as its own receiver is free, so
      // each byte shows up one character time before real hardware would
      // have set RDRF on it. Measured here at 11,524 states against the
      // 11,520 that is six characters exactly. If this ever reads about
      // 13,440 instead, the wire has been given the character delay it is
      // missing, and that is an improvement rather than a regression.
      expect(pair.leader.cycles, greaterThan(6 * 1920));
      expect(pair.leader.cycles, lessThan(7 * 1920));
    });

    test('detach puts back the hook that was there before', () {
      final a = idleCpu();
      final b = idleCpu();
      final kept = <int>[];
      a.sci[0].onTransmit = kept.add;

      final wire = SciWire(a.sci[0], b.sci[0]);
      expect(wire.attached, isTrue);
      expect(a.sci[0].onTransmit, isNot(kept.add));

      wire.detach();
      expect(wire.attached, isFalse);
      openChannel(a.sci[0]);
      transmit(a.sci[0], 0x5A);
      for (var i = 0; i < 4000; i++) {
        a.step();
      }
      expect(kept, [0x5A], reason: 'the original hook is hearing bytes again');
      expect(wire.leftToRight, 0);
    });

    test('detach leaves alone a channel something else has taken over', () {
      final a = idleCpu();
      final b = idleCpu();
      final wire = SciWire(a.sci[0], b.sci[0]);

      final mine = <int>[];
      a.sci[0].onTransmit = mine.add; // somebody else, after the wire
      wire.detach();

      expect(a.sci[0].onTransmit, mine.add,
          reason: 'unhooking what replaced us would be worse than leaving it');
    });
  });

  group('one clock', () {
    test('the two counters stay within one instruction of each other', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      for (var i = 0; i < 200000; i++) {
        if (!pair.step()) break;
      }
      // Nothing on this core is longer than a couple of dozen states, so a
      // pair stepping whichever side is behind cannot be further apart than
      // that. The figure is deliberately loose: what would fail here is a
      // loop that steps one side many times before looking at the other.
      expect(pair.worstSkew, lessThan(64),
          reason: 'worst skew was ${pair.worstSkew} states');
      expect(pair.skew.abs(), lessThan(64));
    });

    test('both sides actually ran, which a skew of zero would not prove', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(100000);
      expect(pair.leaderSteps, greaterThan(1000));
      expect(pair.followerSteps, greaterThan(1000));
    });

    test('catchUp brings the follower up to the leader and no further', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      // Run the leader on its own, the way the window's run loop does.
      for (var i = 0; i < 500; i++) {
        pair.leader.step();
      }
      expect(pair.skew, lessThan(-100), reason: 'the follower is behind');

      expect(pair.catchUp(), isTrue);
      expect(pair.follower.cycles, greaterThanOrEqualTo(pair.leader.cycles));
      expect(pair.skew, lessThan(64), reason: 'caught up, not overshot');
    });

    test('a reset puts both clocks back to a shared zero', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(50000);
      expect(pair.wire.bytes, 0);

      pair.reset();
      expect(pair.leader.cycles, 0);
      expect(pair.follower.cycles, 0);
      expect(pair.skew, 0);
      expect(pair.leaderSteps, 0);
      expect(pair.followerSteps, 0);
      expect(pair.worstSkew, 0);
      expect(pair.wire.attached, isTrue, reason: 'the wire outlives a reset');
    });
  });

  group('a side that stops takes the other with it', () {
    test('a breakpoint on the follower stops the pair and says which side',
        () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(2000);
      pair.follower.instrBreaks.add(pair.follower.pc);

      final before = pair.leader.cycles;
      pair.runToLeaderCycles(1 << 30);

      expect(pair.stopped, isTrue);
      expect(pair.stop, PairStop.broke);
      expect(pair.stoppedName, 'follower');
      expect(pair.leader.cycles - before, lessThan(1000),
          reason: 'the leader stopped with it rather than running away');
    });

    test('a breakpoint on the leader stops it too', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(2000);
      pair.leader.instrBreaks.add(pair.leader.pc);
      pair.runToLeaderCycles(1 << 30);

      expect(pair.stop, PairStop.broke);
      expect(pair.stoppedName, 'leader');
    });

    test('clearStop lets a pair go again after a breakpoint', () {
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(2000);
      final at = pair.follower.pc;
      pair.follower.instrBreaks.add(at);
      pair.runToLeaderCycles(1 << 30);
      expect(pair.stopped, isTrue);

      pair.follower.instrBreaks.remove(at);
      pair.clearStop();
      expect(pair.stopped, isFalse);
      final was = pair.leader.cycles;
      pair.runToLeaderCycles(was + 20000);
      expect(pair.leader.cycles, greaterThan(was));
    });

    test('resuming steps off a breakpoint instead of stopping on it again',
        () {
      // Resume has to mean resume. The follower is sitting on the
      // instruction its breakpoint is set on, and the breakpoint is still
      // there, so a pair that tested it before the first step would stop
      // again where it already was and the window's Run button would do
      // nothing at all.
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(2000);
      pair.follower.instrBreaks.add(pair.follower.pc);
      pair.runToLeaderCycles(1 << 30);
      expect(pair.stopped, isTrue);
      final stoppedAt = pair.follower.cycles;

      pair.clearStop();
      expect(pair.step(), isTrue);
      pair.runToLeaderCycles(pair.leader.cycles + 200);
      expect(pair.follower.cycles, greaterThan(stoppedAt),
          reason: 'it got off the breakpoint');

      // The allowance is for one instruction and not for the run. A
      // breakpoint set after resuming still stops the pair, which is what
      // distinguishes this from simply ignoring the follower's breakpoints.
      pair.follower.instrBreaks.add(pair.follower.pc);
      pair.runToLeaderCycles(pair.leader.cycles + 20000);
      expect(pair.stop, PairStop.broke);
      expect(pair.stoppedName, 'follower');
    });

    test('a halted follower stops the pair instead of hanging catchUp', () {
      // The one failure a user could not recover from. A halted CPU never
      // advances its clock, so a loop that waits for it to catch up would
      // spin until the window was killed.
      final pair = CpuPair.join(leader: busyCpu(), follower: idleCpu());
      pair.runToLeaderCycles(2000);
      pair.follower.halted = true;
      pair.follower.sleeping = false;

      for (var i = 0; i < 2000; i++) {
        pair.leader.step();
      }
      expect(pair.skew, lessThan(0), reason: 'the follower is behind for good');

      expect(pair.catchUp(), isFalse);
      expect(pair.stop, PairStop.halted);
      expect(pair.stoppedName, 'follower');
    });

    test('a sleeping side is not a stopped one', () {
      // A CPU waiting on the SCI is asleep with its clock running, and a
      // pair that called that a halt would stop every time either side
      // waited for the other -- which is most of the protocol.
      final pair = CpuPair.join(leader: idleCpu(), follower: idleCpu());
      pair.follower.halted = true;
      pair.follower.sleeping = true;

      expect(pair.step(), isTrue);
      pair.runToLeaderCycles(20000);
      expect(pair.stopped, isFalse);
      expect(pair.follower.cycles, greaterThan(0),
          reason: 'a sleeping clock still advances');
    });
  });
}
