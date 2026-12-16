// What a bus cycle costs, and why the number is not cosmetic.
//
// The state counts in the H8/300H's instruction table are for memory the
// core reaches in one state, which means on-chip. An external bus cycle
// takes at least two. This firmware runs a two-and-a-half megabyte
// application out of external flash and times things by counting turns of
// a loop, so charging it on-chip rates makes every timeout it sized in real
// time come out short.
//
// The one that matters is H'2351F4, the embroidery link's wait for the
// module's answer. A third off it is the difference between a run that
// stitches and a run that stops a few stitches in because the machine has
// decided the hoop lost its home.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';

final File machineDump = File('bernina_artista180/applicationv3/'
    'MemoryDump-SewingMachine-2026-08-16_13-07-11.bin');

H8Cpu loaded() {
  final cpu = H8Cpu();
  loadRawBinary(machineDump.readAsBytesSync(), 0, cpu.mem.poke);
  return cpu;
}

/// States for one instruction assembled at [at].
int oneInstruction(List<int> code, {int external = 0, int at = 0x1000}) {
  final cpu = H8Cpu()..externalFetchStates = external;
  for (var i = 0; i < code.length; i++) {
    cpu.mem.poke(at + i, code[i]);
  }
  cpu.pc = at;
  final before = cpu.cycles;
  cpu.step();
  return cpu.cycles - before;
}

void main() {
  group('a bare core is a bare H8/300H', () {
    test('it charges nothing extra, which is what the manual tabulates', () {
      final cpu = H8Cpu();
      expect(cpu.externalFetchStates, 0);
      expect(cpu.externalDataStates, 0);
    });

    test('the board costs what its firmware sets the bus controller to', () {
      // H'2009EA, MOV.B #H'FF,R6L / MOV.B R6L,@ABWCR: every area eight bits
      // wide. Then H'FD to ASTCR: area 1, the flash at H'200000, two states
      // a byte and the rest three.
      final image = loaded();
      expect([for (var i = 0; i < 8; i++) image.peekBus(0x2009EA + i)],
          [0xFE, 0xFF, 0x3E, 0xEC, 0xFE, 0xFD, 0x3E, 0xED]);
      // So a word of flash is four states, two more than the table's.
      final cpu = H8Cpu()..useBoardTiming();
      expect(cpu.externalFetchStates, 2 * 2 - 2);
      expect(cpu.externalDataStates, 2);
    });

    test('the cost is per word fetched, not per instruction', () {
      const movl = [0x7A, 0x00, 0x12, 0x34, 0x56, 0x78]; // MOV.L #imm:32,ER0
      const movb = [0xF0, 0x55]; //                          MOV.B #H'55,R0H
      expect(oneInstruction(movl, external: 1) - oneInstruction(movl), 3,
          reason: 'three words fetched, three extra states');
      expect(oneInstruction(movb, external: 1) - oneInstruction(movb), 1,
          reason: 'one word fetched, one extra state');
    });

    test('on-chip RAM answers in one state and is not charged', () {
      const movb = [0xF0, 0x55];
      // H'FFFD10..H'FFFF0F is the on-chip RAM.
      expect(H8Cpu.isOnChipRam(H8Cpu.onChipRamStart), isTrue);
      expect(H8Cpu.isOnChipRam(H8Cpu.onChipRamEnd), isTrue);
      expect(H8Cpu.isOnChipRam(H8Cpu.onChipRamStart - 1), isFalse);
      expect(H8Cpu.isOnChipRam(H8Cpu.onChipRamEnd + 1), isFalse);
      expect(
          oneInstruction(movb, external: 1, at: H8Cpu.onChipRamStart + 0x10),
          oneInstruction(movb, at: H8Cpu.onChipRamStart + 0x10),
          reason: 'code running out of on-chip RAM costs the table price');
    });
  });

  group('the loop the embroidery link measures its timeout in', () {
    // H'2351F4 is link_delay: an outer counter, and inside it 0x1A9 turns
    // of four register instructions --
    //   235208  MOV.W E4,E4
    //   23520A  BEQ  H'235210
    //   23520C  DEC.W #1,E4
    //   23520E  BRA  H'235208
    // -- which the manual puts at 2, 4, 2 and 4 states.
    const innerCount = 0x1A9;

    /// States for [innerCount] turns of the loop, in place in the image.
    int loopStates(int external) {
      final cpu = loaded()..externalFetchStates = external;
      cpu.pc = 0x235208;
      cpu.wr32(7, 0x0FFF00); // somewhere harmless for the stack
      cpu.wr32(4, innerCount << 16); // E4 = the count
      final start = cpu.cycles;
      var guard = 0;
      while (cpu.pc >= 0x235208 && cpu.pc < 0x235210 && guard++ < 100000) {
        cpu.step();
      }
      return cpu.cycles - start;
    }

    test('the loop is the four instructions the timeout rests on', () {
      expect([for (var i = 0; i < 8; i++) loaded().peekBus(0x235208 + i)],
          [0x0D, 0xCC, 0x47, 0x04, 0x1B, 0x5C, 0x40, 0xF8]);
    });

    test('it runs out of external memory, so every fetch is charged', () {
      expect(H8Cpu.isOnChipRam(0x235208), isFalse);
    });

    test('twelve states a turn at one state an access, which is the manual',
        () {
      // One extra turn: the loop is left on the turn that sees nought.
      expect((loopStates(0) / (innerCount + 1)).round(), 12);
    });

    test('sixteen at two states, a third longer', () {
      expect((loopStates(1) / (innerCount + 1)).round(), 16);
      expect(loopStates(1) / loopStates(0), closeTo(4 / 3, 0.01));
    });

    test('a third is more than the whole margin of the answer window', () {
      // State H'0D sends the module a request for the next stitch and then
      // waits in link_delay(8). Measured on the paired images, the window
      // and the exchange it has to cover:
      //
      //   one state an access   window 60,966..65,560   lost 3 of 30
      //   two states an access  window 86,500..91,467   lost 0 of 192
      //
      // and the exchange -- fourteen bytes out and the answer back at
      // 57600 baud, with the module's stitch arithmetic in the middle --
      // ran 52,850..66,092 states. The two distributions straddle each
      // other at one state and do not at two, which is the difference
      // between a run that stops every tenth stitch and one that does not.
      const exchangeAtItsLongest = 66092;
      const windowOneState = 65560; // the longest seen, still not enough
      const windowTwoState = 86500; // the shortest seen, and enough
      expect(windowOneState, lessThan(exchangeAtItsLongest));
      expect(windowTwoState, greaterThan(exchangeAtItsLongest));
      // link_delay(8) is eight outer turns, each one inner loop plus one
      // call to the host service. Both run out of external memory, so both
      // grow; the inner loop is about half of it, and the service the rest.
      final perTurn = (windowTwoState - windowOneState) / 8;
      final loopShare = (loopStates(1) - loopStates(0)) / perTurn;
      expect(loopShare, greaterThan(0.4),
          reason: 'the inner loop is a large share of the growth');
      expect(loopShare, lessThan(1.0),
          reason: 'but not all of it -- the host service grows too');
    });
  });
}
