// The main shaft's three position sensors.
//
// sew_position_sense (H'20A47C) packs them into the code at H'FFFEC0 and
// sew_running_flags (H'2037FE) calls H'00 and H'01 the needle at rest. None
// of that was drivable before: port B read back what the firmware wrote and
// the latch fell through to the memory image, so the needle sat wherever the
// dump was taken and firmware waiting for the stop position waited for ever.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';

/// Where the firmware leaves the packed code.
const int needleCode = 0xFFFEC0;

/// The embroidery precondition check, which is the authority on what the
/// stop position is.
const int stopCheck = 0x244D64;

/// Where it leaves the message it wants put up.
const int pendingMessage = 0x114DB9;

/// "Needle must be in the stop position".
const int needleStopMessage = 0x03;

/// "Raise presser foot".
const int raisePresserFootMessage = 0x02;

/// MACHINE_FLAGS; bit 3 is the presser foot.
const int machineFlags = 0xFFFEC1;

void main() {
  group('a latch is not one thing', () {
    test('lines nobody holds still read as memory', () {
      final e = ExternalInputs(name: 'latch', base: 0x080000, size: 0x10);
      expect(e.driven, isFalse);
      expect(e.read(0x70), 0x70);
    });

    test('a held line overrides, and only that line', () {
      final e = ExternalInputs(name: 'latch', base: 0x080000, size: 0x10);
      e.hold(2, true);
      expect(e.driven, isTrue);
      // Bit 2 forced high; bit 4 (the handwheel's) still comes from memory.
      expect(e.read(0x70), 0x74);
      e.hold(4, false);
      expect(e.read(0x70), 0x64, reason: 'bit 4 now held low');
      e.release(4);
      expect(e.read(0x70), 0x74, reason: 'and released back to memory');
    });

    test('the whole-latch value is still honoured underneath', () {
      final e = ExternalInputs(name: 'latch', base: 0x080000, size: 0x10);
      e.value = 0x00;
      e.hold(1, true);
      expect(e.read(0xFF), 0x02,
          reason: 'the typed byte supplies the rest, not memory');
    });
  });

  group('the needle drives its three sensors', () {
    test('up is a code the stop check accepts, down is not', () {
      final n = NeedleShaft();
      expect(n.position, NeedlePosition.up);
      expect(n.code, 0x04);
      expect(n.inStopPosition, isTrue);
      n.position = NeedlePosition.down;
      expect(n.code, 0x00);
      expect(n.inStopPosition, isFalse);
    });

    test('only H\'04 and H\'06 are the stop position', () {
      expect(stopCodes, {0x04, 0x06},
          reason: 'what H\'244D64 accepts; the other six ask for message 3');
    });

    test('each line is driven to its own bit of the code', () {
      final n = NeedleShaft();
      final pins = <String, bool>{};
      final latch = <int, bool>{};
      n.holdPin = (dr, bit, high) => pins['$dr/$bit'] = high;
      n.holdLatch = (bit, high) => latch[bit] = high;

      n.position = NeedlePosition.up; // code 4: only the port B line
      expect(pins['${NeedleShaft.portBdr}/${NeedleShaft.portBbit}'], isTrue);
      expect(latch[NeedleShaft.latchBitHigh], isFalse);
      expect(latch[NeedleShaft.latchBitLow], isFalse);

      n.position = NeedlePosition.down; // code 0: nothing held high
      expect(pins['${NeedleShaft.portBdr}/${NeedleShaft.portBbit}'], isFalse);
      expect(latch[NeedleShaft.latchBitHigh], isFalse);
      expect(latch[NeedleShaft.latchBitLow], isFalse);
    });

    test('attaching drives the lines at once, detaching lets them go', () {
      final cpu = H8Cpu();
      final latch = cpu.externalInputFor(NeedleShaft.latchBase)!;
      expect(latch.drivenMask, 0, reason: 'nothing attached yet');

      cpu.attachNeedle(NeedleShaft());
      expect(latch.drivenMask & 0x06, 0x06,
          reason: 'both latch lines held the moment it is attached');
      expect(cpu.pinIsDriven(NeedleShaft.portBdr, NeedleShaft.portBbit),
          isTrue);

      cpu.detachNeedle();
      expect(latch.drivenMask & 0x06, 0,
          reason: 'and let go again, back to the memory image');
      expect(cpu.pinIsDriven(NeedleShaft.portBdr, NeedleShaft.portBbit),
          isFalse);
    });

    test('the handwheel line on the same latch is left alone', () {
      final cpu = H8Cpu();
      final latch = cpu.externalInputFor(NeedleShaft.latchBase)!;
      cpu.attachNeedle(NeedleShaft());
      // Bit 4 is the handwheel's second sensor. Driving the needle must not
      // touch it, which a whole-byte write would have done.
      expect(latch.drivenMask & 0x10, 0);
      expect(latch.read(0x70) & 0x10, 0x10);
    });
  });

  group('against the real firmware', () {
    final dump = File('bernina_artista180/applicationv3/'
        'MemoryDump-SewingMachine-2026-08-16_13-07-11.bin');
    final have = dump.existsSync();

    H8Cpu boot() {
      final cpu = H8Cpu();
      cpu.attachKeypad(Keypad());
      cpu.attachEeprom(I2cEeprom());
      loadRawBinary(dump.readAsBytesSync(), 0, cpu.mem.poke);
      final p4 = H8Cpu.ports.firstWhere((p) => p.name == '4');
      cpu.setPin(p4.drAddr, 7, true);
      cpu.reset();
      return cpu;
    }

    void run(H8Cpu cpu, int n) {
      for (var i = 0; i < n && !cpu.halted; i++) {
        cpu.step();
      }
    }

    test('every code the three sensors can make arrives at H\'FFFEC0', () {
      final cpu = boot();
      final n = NeedleShaft();
      cpu.attachNeedle(n);
      run(cpu, 40000000);

      final latch = cpu.externalInputFor(NeedleShaft.latchBase)!;
      for (var want = 0; want < 8; want++) {
        cpu.setPin(
            NeedleShaft.portBdr, NeedleShaft.portBbit, (want & 0x04) != 0);
        latch.hold(NeedleShaft.latchBitHigh, (want & 0x02) != 0);
        latch.hold(NeedleShaft.latchBitLow, (want & 0x01) != 0);
        run(cpu, 400000);
        expect(cpu.peekBus(needleCode), want,
            reason: 'sew_position_sense packs the three sensors in order');
      }
    }, skip: have ? false : 'needs the machine dump');

    // The firmware's own answer, not ours: call the embroidery precondition
    // check in the ROM and see which codes it lets through. This is the test
    // that would have caught driving H'01 for "up".
    test('the ROM stop check accepts up and refuses down', () {
      final cpu = boot();
      final n = NeedleShaft();
      cpu.attachNeedle(n);
      run(cpu, 40000000);

      /// Calls H'244D64 and returns the message it asked for, 0 for none.
      int askStopCheck() {
        cpu.mem.poke(pendingMessage, 0x00);
        final savedEr = List<int>.from(cpu.er);
        final savedPc = cpu.pc;
        const sentinel = 0x210000;
        final sp = cpu.er[7] - 4;
        cpu.er[7] = sp;
        cpu.mem.poke(sp, 0x00);
        cpu.mem.poke(sp + 1, (sentinel >> 16) & 0xFF);
        cpu.mem.poke(sp + 2, (sentinel >> 8) & 0xFF);
        cpu.mem.poke(sp + 3, sentinel & 0xFF);
        cpu.pc = stopCheck;
        var guard = 0;
        while (cpu.pc != sentinel && guard++ < 500000 && !cpu.halted) {
          cpu.step();
        }
        final asked = cpu.peekBus(pendingMessage);
        for (var k = 0; k < 8; k++) {
          cpu.er[k] = savedEr[k];
        }
        cpu.pc = savedPc;
        return asked;
      }

      n.position = NeedlePosition.up;
      run(cpu, 400000);
      expect(cpu.peekBus(needleCode), NeedlePosition.up.code);
      expect(askStopCheck(), 0,
          reason: 'the stop position, so the run may start');

      n.position = NeedlePosition.down;
      run(cpu, 400000);
      expect(cpu.peekBus(needleCode), NeedlePosition.down.code);
      expect(askStopCheck(), needleStopMessage,
          reason: '"Needle must be in the stop position"');
    }, skip: have ? false : 'needs the machine dump');

    test('every code the ROM accepts is in stopCodes, and no other', () {
      final cpu = boot();
      cpu.attachNeedle(NeedleShaft());
      run(cpu, 40000000);
      final latch = cpu.externalInputFor(NeedleShaft.latchBase)!;
      final accepted = <int>{};
      for (var code = 0; code < 8; code++) {
        cpu.setPin(
            NeedleShaft.portBdr, NeedleShaft.portBbit, (code & 0x04) != 0);
        latch.hold(NeedleShaft.latchBitHigh, (code & 0x02) != 0);
        latch.hold(NeedleShaft.latchBitLow, (code & 0x01) != 0);
        run(cpu, 400000);
        cpu.mem.poke(pendingMessage, 0x00);
        final savedEr = List<int>.from(cpu.er);
        final savedPc = cpu.pc;
        const sentinel = 0x210000;
        final sp = cpu.er[7] - 4;
        cpu.er[7] = sp;
        cpu.mem.poke(sp, 0x00);
        cpu.mem.poke(sp + 1, (sentinel >> 16) & 0xFF);
        cpu.mem.poke(sp + 2, (sentinel >> 8) & 0xFF);
        cpu.mem.poke(sp + 3, sentinel & 0xFF);
        cpu.pc = stopCheck;
        var guard = 0;
        while (cpu.pc != sentinel && guard++ < 500000 && !cpu.halted) {
          cpu.step();
        }
        if (cpu.peekBus(pendingMessage) == 0) accepted.add(code);
        for (var k = 0; k < 8; k++) {
          cpu.er[k] = savedEr[k];
        }
        cpu.pc = savedPc;
      }
      expect(accepted, stopCodes);
    }, skip: have ? false : 'needs the machine dump');
  });
  _presserFootTests();
}

// The presser foot lever: one line on the same latch, and the second thing
// the embroidery precondition check looks at.
void _presserFootTests() {
  /// Calls H'244D64 and returns the message it asked for, 0 for none.
  int askStopCheck(H8Cpu cpu) {
    cpu.mem.poke(pendingMessage, 0x00);
    final savedEr = List<int>.from(cpu.er);
    final savedPc = cpu.pc;
    const sentinel = 0x210000;
    final sp = cpu.er[7] - 4;
    cpu.er[7] = sp;
    cpu.mem.poke(sp, 0x00);
    cpu.mem.poke(sp + 1, (sentinel >> 16) & 0xFF);
    cpu.mem.poke(sp + 2, (sentinel >> 8) & 0xFF);
    cpu.mem.poke(sp + 3, sentinel & 0xFF);
    cpu.pc = stopCheck;
    var guard = 0;
    while (cpu.pc != sentinel && guard++ < 500000 && !cpu.halted) {
      cpu.step();
    }
    final asked = cpu.peekBus(pendingMessage);
    for (var k = 0; k < 8; k++) {
      cpu.er[k] = savedEr[k];
    }
    cpu.pc = savedPc;
    return asked;
  }

  group('the presser foot', () {
    test('raised holds its line low, lowered holds it high', () {
      final f = PresserFoot();
      final held = <int, bool>{};
      f.holdLatch = (bit, high) => held[bit] = high;

      expect(f.position, FootPosition.raised);
      expect(f.isRaised, isTrue);
      f.apply();
      expect(held[PresserFoot.latchBit], isFalse);

      f.position = FootPosition.lowered;
      expect(f.isRaised, isFalse);
      expect(held[PresserFoot.latchBit], isTrue);
    });

    test('it drives the needle latch without touching the needle', () {
      final cpu = H8Cpu();
      final latch = cpu.externalInputFor(PresserFoot.latchBase)!;
      cpu.attachNeedle(NeedleShaft());
      cpu.attachPresserFoot(PresserFoot());
      // Bit 7 is the foot; bits 1 and 2 are the needle's; bit 4 is the
      // handwheel's and belongs to neither.
      expect(latch.drivenMask & 0x80, 0x80);
      expect(latch.drivenMask & 0x06, 0x06);
      expect(latch.drivenMask & 0x10, 0);

      cpu.detachPresserFoot();
      expect(latch.drivenMask & 0x80, 0, reason: 'the foot let go');
      expect(latch.drivenMask & 0x06, 0x06,
          reason: 'and the needle kept its own lines');
    });

    group('against the real firmware', () {
      final dump = File('bernina_artista180/applicationv3/'
          'MemoryDump-SewingMachine-2026-08-16_13-07-11.bin');
      final have = dump.existsSync();

      test('a lowered foot is what gets "Raise presser foot"', () {
        final cpu = H8Cpu();
        cpu.attachKeypad(Keypad());
        cpu.attachEeprom(I2cEeprom());
        loadRawBinary(dump.readAsBytesSync(), 0, cpu.mem.poke);
        final p4 = H8Cpu.ports.firstWhere((p) => p.name == '4');
        cpu.setPin(p4.drAddr, 7, true);
        cpu.reset();
        final needle = NeedleShaft()..position = NeedlePosition.up;
        final foot = PresserFoot();
        cpu.attachNeedle(needle);
        cpu.attachPresserFoot(foot);
        void run(int n) {
          for (var i = 0; i < n && !cpu.halted; i++) {
            cpu.step();
          }
        }

        run(40000000);
        // The needle is held in the stop position throughout, so it is
        // never what the check is objecting to.
        expect(cpu.peekBus(needleCode), NeedlePosition.up.code);

        foot.position = FootPosition.raised;
        run(400000);
        expect(cpu.peekBus(machineFlags) & 0x08, 0,
            reason: 'analog_scan copies latch bit 7 into MACHINE_FLAGS.3');
        expect(askStopCheck(cpu), 0, reason: 'foot up, so the run may start');

        foot.position = FootPosition.lowered;
        run(400000);
        expect(cpu.peekBus(machineFlags) & 0x08, 0x08);
        expect(askStopCheck(cpu), raisePresserFootMessage);
      }, skip: have ? false : 'needs the machine dump');
    });
  });
}
