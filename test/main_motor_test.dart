// The sewing motor, and the shaft it turns.
//
// The firmware never writes the phase code at H'FFFEC0 -- sew_position_sense
// only reads the three sensors -- so before this nothing turned the shaft and
// every wait on a stitch phase was a wait for ever. The machine could be
// made to want to sew and never to sew.
//
// The order the eight codes come round in is not written down anywhere in
// the ROM, so it has to be recovered from what the ROM waits for. The first
// group below is the evidence, taken out of the image as bytes rather than
// read off the reconstruction, because the reconstruction's comments have
// been wrong before.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/main_motor.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';

/// Where the firmware leaves the packed phase code.
const int needleCode = 0xFFFEC0;

/// MOTOR_MODE.
const int motorMode = 0xFFFEC6;

/// SPEED_OUT -- the demand main_motor_speed_set is handed.
const int speedOut = 0xFFFEC8;

/// How long the last stitch took, in milliseconds. Written only on the
/// transition from phase H'05 to phase H'01.
const int stitchTime = 0x114DD8;

final File machineDump = File('bernina_artista180/applicationv3/'
    'MemoryDump-SewingMachine-2026-08-16_13-07-11.bin');

/// The mark main_motor_speed_set (H'20DA2E) writes for [demand].
int markFor(int demand) => demand < demandOff
    ? MainMotor.markOff
    : MainMotor.sewingPeriod - (demand - 1) * 0x2B;

/// How many bits are set in [v].
int _bits(int v) => v.toRadixString(2).replaceAll('0', '').length;

/// A motor with no CPU behind it, running at [demand].
({MainMotor motor, List<int> codes, Map<int, int> channels}) bench(
  int demand, {
  bool winder = false,
  bool running = true,
}) {
  final m = MainMotor();
  final codes = <int>[];
  final channels = <int, int>{};
  final mark = markFor(demand);
  m.readMark = () => mark;
  m.readPeriod = () => MainMotor.sewingPeriod;
  m.readRunning = () => running;
  m.winderHasDrive = () => winder;
  m.driveCode = codes.add;
  m.holdChannel = (c, v) => channels[c] = v;
  return (motor: m, codes: codes, channels: channels);
}

void main() {
  group('the firmware facts the order rests on', () {
    final have = machineDump.existsSync();

    /// Every even address in the application flash where [hex] appears.
    List<int> findAll(String hex) {
      final bytes = machineDump.readAsBytesSync();
      final want = [
        for (var i = 0; i < hex.length; i += 2)
          int.parse(hex.substring(i, i + 2), radix: 16)
      ];
      final out = <int>[];
      final end = bytes.length < 0x300000 ? bytes.length : 0x300000;
      for (var a = 0x200000; a + want.length <= end; a += 2) {
        var ok = true;
        for (var k = 0; k < want.length; k++) {
          if (bytes[a + k] != want[k]) {
            ok = false;
            break;
          }
        }
        if (ok) out.add(a);
      }
      return out;
    }

    test('the stitch capture compares H\'05 against H\'01, and only there',
        () {
      // H'20A4BA, inside sew_position_sense:
      //   MOV.B  @H'FFFEC0:24,R6L     6A 2E 00 FF FE C0
      //   CMP.B  #H'05,R6L            AE 05
      //   BNE    +H'18                46 18
      //   CMP.B  #H'01,R5L            AD 01
      // R6L is the code still standing in H'FFFEC0 and R5L is the one about
      // to replace it, so H'01 follows H'05 with nothing in between -- at a
      // millisecond a sample, a gap would mean this never fired and the
      // stitch time at H'114DD8 were never written.
      expect(findAll('6A2E00FFFEC0AE054618AD01'), [0x20A4BA],
          reason: 'one place, and that is sew_position_sense');
    }, skip: have ? false : 'needs the machine dump');

    test('the settling sub-machine waits for H\'06, then H\'07, then H\'05',
        () {
      // module_state_machine's H'114D65 steps, in the order the switch on
      // it runs them. Each advances the step the moment its code arrives,
      // so these three are in that rotational order.
      expect(findAll('6A2E00FFFEC0AE06'), contains(0x235B4C));
      expect(findAll('6A2E00FFFEC0AE07'), contains(0x235BA6));
      expect(findAll('6A2E00FFFEC0AE05'), contains(0x235BE4));
      expect(0x235B4C, lessThan(0x235BA6));
      expect(0x235BA6, lessThan(0x235BE4));
    }, skip: have ? false : 'needs the machine dump');

    test('the stop hunt arms at H\'06 and fires at H\'04, arms at H\'01 and '
        'fires at H\'02', () {
      // main_motor_service MOTOR_MODE 3, which loads H'FFFEC0 into R4L once
      // at the top of the routine (H'20DB2E) and compares it four times.
      // An arm and its fire are adjacent: a gap would let the brake land
      // somewhere that is not a stopping place.
      final bytes = machineDump.readAsBytesSync();
      int? firstAt(int from, int to, int imm) {
        for (var a = from; a < to; a += 2) {
          if (bytes[a] == 0xAC && bytes[a + 1] == imm) return a;
        }
        return null;
      }

      expect(findAll('6A2C00FFFEC0'), contains(0x20DB2E),
          reason: 'the code is read once, into R4L');
      expect(firstAt(0x20DD00, 0x20DF00, 0x04), 0x20DD4A); // fire
      expect(firstAt(0x20DD00, 0x20DF00, 0x06), 0x20DD6C); // arm
      expect(firstAt(0x20DD00, 0x20DF00, 0x02), 0x20DD96); // fire
      expect(firstAt(0x20DD00, 0x20DF00, 0x01), 0x20DDB8); // arm
    }, skip: have ? false : 'needs the machine dump');
    test('the eight phase bodies call only four sets of motors', () {
      // The millisecond service dispatches on H'FFFEC0 through the jump
      // table at H'20A748, and what each body does is which of the
      // auxiliary motors' demand routines it calls. Pulled out of the
      // image as BSR displacements, so this is the ROM and not the
      // reconstruction's idea of the ROM.
      final bytes = machineDump.readAsBytesSync();
      int long(int a) =>
          (bytes[a] << 24) | (bytes[a + 1] << 16) | (bytes[a + 2] << 8) |
              bytes[a + 3];

      const table = 0x20A748;
      const afterLast = 0x20A87E;
      final targets = [for (var i = 0; i < 8; i++) long(table + 4 * i)];
      final bounds = (targets.toSet()..add(afterLast)).toList()..sort();

      /// The routines body [code] calls, in the order it calls them.
      List<int> callsOf(int code) {
        final a = targets[code];
        final end = bounds[bounds.indexOf(a) + 1];
        final out = <int>[];
        var k = a;
        while (k < end) {
          if (bytes[k] == 0x55) {
            var d = bytes[k + 1];
            if (d >= 0x80) d -= 0x100;
            out.add(k + 2 + d);
            k += 2;
          } else if (bytes[k] == 0x5C) {
            var d = (bytes[k + 2] << 8) | bytes[k + 3];
            if (d >= 0x8000) d -= 0x10000;
            out.add(k + 4 + d);
            k += 4;
          } else {
            k++;
          }
        }
        return out;
      }

      const hookPos = 0x20A652;
      const feed = 0x20A5BE;
      const thread = 0x20A6BA;
      const hookWidth = 0x20A61A;
      const needle = 0x20A568;

      for (final code in [0x00, 0x01, 0x02]) {
        expect(callsOf(code), [hookPos, feed, thread], reason: 'code $code');
      }
      for (final code in [0x03, 0x05]) {
        expect(callsOf(code), [thread], reason: 'code $code');
      }
      for (final code in [0x04, 0x06]) {
        expect(callsOf(code), [hookWidth, needle, thread],
            reason: 'code $code');
      }
      expect(callsOf(0x07), [needle, thread]);

      // And that is what phaseGroups says.
      expect(phaseGroups, [
        [0x00, 0x01, 0x02],
        [0x03, 0x05],
        [0x04, 0x06],
        [0x07],
      ]);
    }, skip: have ? false : 'needs the machine dump');
  });

  group('the orders those facts allow', () {
    /// Every cycle of the eight codes, counted once each by pinning H'06
    /// first.
    List<List<int>> allCycles() {
      final out = <List<int>>[];
      void perm(List<int> left, List<int> acc) {
        if (left.isEmpty) {
          out.add(List.of(acc));
          return;
        }
        for (var i = 0; i < left.length; i++) {
          perm([...left.sublist(0, i), ...left.sublist(i + 1)],
              [...acc, left[i]]);
        }
      }

      perm([0, 1, 2, 3, 4, 5, 7], [6]);
      return out;
    }

    test('are twelve of the five thousand and forty', () {
      final cycles = allCycles();
      expect(cycles.length, 5040);
      final kept = cycles.where(keepsFirmwareOrder).toList();
      expect(kept.length, 12,
          reason: 'the four facts narrow it this far and no further');
    });

    test('and the interlock narrows the twelve to exactly one', () {
      // Fact 5: each group of codes the firmware treats alike has to be one
      // unbroken arc of the revolution. Of the twelve cycles the waits
      // allow, one is.
      final kept = allCycles()
          .where(keepsFirmwareOrder)
          .where(keepsPhaseGrouping)
          .toList();
      expect(kept.length, 1, reason: 'the derivation has to end somewhere');
      expect(kept.single, defaultPhaseOrder);
    });

    test('and the one the model uses is the one that survives', () {
      expect(isCompleteOrder(defaultPhaseOrder), isTrue);
      expect(keepsFirmwareOrder(defaultPhaseOrder), isTrue);
      expect(keepsPhaseGrouping(defaultPhaseOrder), isTrue);
    });

    test('the four arcs tile the revolution and leave nothing over', () {
      var covered = 0;
      for (final group in phaseGroups) {
        covered += group.length;
      }
      expect(covered, defaultPhaseOrder.length);
      // In order round the cycle: [6 4] [7] [3 5] [1 2 0].
      expect(defaultPhaseOrder, [6, 4, 7, 3, 5, 1, 2, 0]);
    });

    test('an order that breaks a fact is refused', () {
      // H'05 no longer next to H'01.
      expect(keepsFirmwareOrder([6, 4, 7, 3, 5, 2, 1, 0]), isFalse);
      // Not all eight codes.
      expect(keepsFirmwareOrder([6, 4, 7, 3, 5, 1, 2, 2]), isFalse);
      expect(isCompleteOrder([6, 4, 7, 3, 5, 1, 2]), isFalse);
    });
  });

  group('the motor on its own', () {
    test('PWM readbacks follow live configuration and restore public values', () {
      final motor = MainMotor();
      var mark = 0, period = MainMotor.sewingPeriod;
      var running = true;
      var tacho = -1, holds = 0;
      motor.readMark = () => mark;
      motor.readPeriod = () => period;
      motor.readRunning = () => running;
      motor.holdChannel = (channel, value) {
        expect(channel, MainMotor.tachoChannel);
        tacho = value;
        holds++;
      };
      final fullDuty = (0xDC - 1) * 0x2B / MainMotor.sewingPeriod;
      for (final config in [
        (markFor(0x19), MainMotor.sewingPeriod, true),
        (markFor(0x19), MainMotor.sewingPeriod, true),
        (markFor(0xDC), MainMotor.sewingPeriod, true),
        (markFor(0xDC), MainMotor.sewingPeriod, false),
        (markFor(0xDC), MainMotor.sewingPeriod, true),
        (MainMotor.markOff, MainMotor.sewingPeriod, true),
        (0x0E67 - (0x40 - 1) * 0x0E, 0x0E67, true),
        (0, 0, true),
        (markFor(0x19), MainMotor.sewingPeriod, true),
      ]) {
        (mark, period, running) = config;
        motor.duty = -1;
        motor.demand = -1;
        motor.tick(0);
        if (!running || period <= 0 || mark >= period) {
          expect(motor.duty, 0);
          expect(motor.demand, 0);
          expect(tacho, restReading);
        } else {
          final duty = (period - mark) / period;
          final step = period == MainMotor.sewingPeriod ? 0x2B : 0x0E;
          expect(motor.duty, duty);
          expect(motor.demand, ((period - mark) / step).round() + 1);
          expect(tacho, (tachoFloor + (0xFF - tachoFloor) *
              (duty / fullDuty).clamp(0.0, 1.0)).round().clamp(0, 0xFF));
        }
      }
      expect(holds, 9);
    });

    test('cached rates follow PWM, clock and phase-order changes exactly', () {
      final b = bench(0xDC);
      var cycles = 0;
      var mark = markFor(0xDC);
      b.motor.readMark = () => mark;
      b.motor.tick(cycles);
      for (final (hz, demand) in [
        (11059200.0, 0xDC),
        (11059200.0, 0x40),
        (5529600.0, 0x40),
        (22118400.0, 0xDC),
      ]) {
        mark = markFor(demand);
        b.motor.tick(cycles);
        b.motor.cpuHz = hz;
        b.motor.phaseOrder = b.motor.phaseOrder.reversed.toList();
        b.motor.seekCode(b.motor.phaseOrder.first);
        b.codes.clear();
        final before = b.motor.stitches;
        final period = hz * 60 / b.motor.stitchesPerMinute;
        for (var phase = 1; phase <= 80; phase++) {
          b.motor.tick(cycles + (period * (phase + 0.5) / 8).ceil());
        }
        cycles += (period * 11).ceil();
        expect(b.motor.stitches, before + 10);
        expect(b.codes, List.generate(80, (i) => b.motor.phaseOrder[(i + 1) % 8]));
      }
    });

    test('unchanged PWM still drives callbacks and responds to the winder', () {
      final b = bench(0xDC);
      var winding = false;
      b.motor.winderHasDrive = () => winding;
      b.motor.tick(0);
      b.motor.tick(100);
      b.channels.clear();
      b.motor.tick(200);
      expect(b.codes, [defaultPhaseOrder.first, defaultPhaseOrder.first]);
      expect(b.channels[MainMotor.tachoChannel], 0xFF);
      winding = true;
      b.motor.tick(10000000);
      expect(b.motor.stitches, 0);
      expect(b.codes, hasLength(2));
      expect(b.channels[MainMotor.tachoChannel], 0xFF);
      winding = false;
      var held = -1;
      b.motor.holdChannel = (_, value) => held = value;
      b.motor.tick(10000100);
      expect(b.motor.stitches, 0);
      expect(b.codes, hasLength(3));
      expect(held, 0xFF);
    });

    test('the demand comes back out of the mark the firmware wrote', () {
      // main_motor_speed_set is the only thing that writes GRA4 for the
      // sewing motor, so the mark and the period are between them the
      // demand -- which is the number the ROM's own speed scale is in.
      for (var d = demandOff; d <= 0xDC; d++) {
        final b = bench(d);
        b.motor.tick(0);
        expect(b.motor.demand, d, reason: 'demand H\'${d.toRadixString(16)}');
      }
    });

    test('a mark parked past the period is the motor off', () {
      final b = bench(0x05); // below H'0A, so GRA4 = H'2B98
      b.motor.tick(0);
      expect(b.motor.demand, 0);
      expect(b.motor.turning, isFalse);
      expect(b.motor.duty, 0);
      expect(b.channels[MainMotor.tachoChannel], restReading);
    });

    test('a stopped channel is the motor off however the mark is set', () {
      final b = bench(0xDC, running: false);
      b.motor.tick(0);
      expect(b.motor.turning, isFalse);
      expect(b.channels[MainMotor.tachoChannel], restReading);
    });

    test('the tacho stays above the threshold the firmware brakes on', () {
      // main_motor_service in MOTOR_MODE 1 takes channel 3 below H'32 as a
      // stall and brakes after H'1388 ms. The whole turning range has to
      // sit above it or the slowest seam would stop itself.
      for (var d = 0x19; d <= 0xDC; d++) {
        final b = bench(d);
        b.motor.tick(0);
        expect(b.channels[MainMotor.tachoChannel], greaterThanOrEqualTo(0x32),
            reason: 'demand H\'${d.toRadixString(16)}');
        expect(b.channels[MainMotor.tachoChannel], lessThanOrEqualTo(0xFF));
      }
    });

    test('the bobbin winder takes the drive and the shaft stands still', () {
      final b = bench(0xDC, winder: true);
      b.motor.tick(0);
      b.motor.tick(50 * 1000 * 1000);
      expect(b.motor.demand, 0xDC, reason: 'the motor is running');
      expect(b.motor.turning, isFalse, reason: 'but the shaft is not');
      expect(b.motor.stitches, 0);
      expect(b.channels[MainMotor.tachoChannel], greaterThan(0),
          reason: 'the tacho still reads the motor, which is turning');
    });

    test('the shaft walks the order and counts a stitch a revolution', () {
      final b = bench(0xDC);
      b.motor.tick(0);
      final perStitch = b.motor.cpuHz * 60 / b.motor.stitchesPerMinute;
      // Ten revolutions, a phase at a time, so every code is seen in order.
      final want = <int>[];
      for (var r = 0; r < 11; r++) {
        want.addAll(defaultPhaseOrder);
      }
      // Each target is half way through a phase, so the i-th tick has i
      // phases behind it and is clear of the sliver after an edge where the
      // sensors can still be on their way (see edgePassesThrough).
      for (var i = 1; i <= 80; i++) {
        b.motor.tick((perStitch * (i + 0.5) / 8).ceil());
      }
      expect(b.motor.stitches, 10);
      // The first code driven is the one after the resting phase, so the
      // walk starts at index 1 and comes round.
      expect(b.codes.length, 80);
      expect(b.codes.first, defaultPhaseOrder[1]);
      expect(b.codes, want.sublist(1, 81));
    });

    test('an interval while the motor was off is not counted', () {
      // The same lesson as the ITU: the model measures by the difference
      // between calls, so a stretch nobody counted must not come back as a
      // lurch the first time the motor starts.
      final m = MainMotor();
      var mark = MainMotor.markOff;
      m.readMark = () => mark;
      m.readPeriod = () => MainMotor.sewingPeriod;
      m.readRunning = () => true;
      m.driveCode = (_) {};
      m.holdChannel = (_, _) {};

      m.tick(0);
      m.tick(500 * 1000 * 1000); // a long idle with the motor off
      expect(m.stitches, 0);
      mark = markFor(0xDC);
      m.tick(500 * 1000 * 1000 + 10);
      expect(m.stitches, 0, reason: 'ten states is not forty seams');
    });

    test('seeking a code puts the shaft where the handwheel left it', () {
      final b = bench(0x00);
      expect(b.motor.seekCode(0x03), isTrue);
      expect(b.motor.code, 0x03);
      expect(b.motor.seekCode(0x19), isFalse, reason: 'not one of the eight');
    });
  });

  group('the sensors on the H\'03 -> H\'05 edge', () {
    // sew_position_sense reads port B (code bit 2) first and the latch (bits
    // 1 and 0) after it. A read that straddles an edge where bit 2 and the
    // low bits change together sees half of each code, and on this edge
    // that half-and-half is H'01 -- which state H'0D of the module's state
    // machine takes for the needle having overrun, and gives the design up.

    /// The full-speed shaft, phase by phase.
    final perPhase = 11059200 * 60 / maxStitchesPerMinute / 8;

    /// Where the shaft turns from H'03 into H'05, starting from phase 0.
    final edge = (perPhase * defaultPhaseOrder.indexOf(0x05)).round();

    /// What [read] says at every state from [from] to [to], with the shaft
    /// turning at full speed from phase 0.
    List<int> timeline(int from, int to, int Function(MainMotor) read) {
      final b = bench(0xDC);
      b.motor.tick(0);
      b.motor.tick(from - 1);
      return [
        for (var c = from; c <= to; c++) read(b.motor..tick(c)),
      ];
    }

    /// A read that takes bit 2 at each state and the low bits [w] later.
    Set<int> splitReads(List<int> codes, int w) => {
          for (var t = 0; t + w < codes.length; t++)
            (codes[t] & 0x04) | (codes[t + w] & 0x03),
        };

    test('each in-between code is one sensor away from both ends', () {
      for (final MapEntry(key: (from, to), value: via)
          in edgePassesThrough.entries) {
        final at = defaultPhaseOrder.indexOf(from);
        expect(defaultPhaseOrder[(at + 1) % 8], to,
            reason: 'H\'${from.toRadixString(16)} -> '
                'H\'${to.toRadixString(16)} is not an edge of the order');
        expect(_bits(from ^ via), 1);
        expect(_bits(via ^ to), 1);
      }
    });

    test('the shaft shows H\'07 between them, for the lead and no longer', () {
      final codes = timeline(edge - 1000, edge + 1000, (m) => m.sensorCode);
      final runs = <int>[];
      for (final c in codes) {
        if (runs.isEmpty || runs.last != c) runs.add(c);
      }
      expect(runs, [0x03, 0x07, 0x05]);
      expect(codes.where((c) => c == 0x07).length,
          closeTo(perPhase * edgeLead, 2));
      expect(perPhase * edgeLead, greaterThan(300),
          reason: 'the lead must outlast the firmware\'s split read');
    });

    test('a read split across the edge never gives H\'01', () {
      final codes = timeline(edge - 1000, edge + 1000, (m) => m.sensorCode);
      for (final w in [1, 10, 50, 100, 200, 300]) {
        final seen = splitReads(codes, w);
        expect(seen, isNot(contains(0x01)), reason: 'split by $w states');
        expect(seen.difference({0x03, 0x07, 0x05}), isEmpty);
      }
    });

    test('which it did when all three sensors changed at once', () {
      // The phase code itself is the edge taken whole, as the shaft used to
      // present it. This is the test failing the way the machine did.
      final codes = timeline(edge - 1000, edge + 1000, (m) => m.code);
      expect(splitReads(codes, 50), contains(0x01));
    });

    test('a needle the handwheel left at H\'05 shows H\'05', () {
      final b = bench(0xDC);
      expect(b.motor.seekCode(0x05), isTrue);
      b.motor.tick(0);
      b.motor.tick(10);
      expect(b.codes.last, 0x05,
          reason: 'it was put there, not turned there over the edge');
    });
  });

  group('against the real firmware', () {
    final have = machineDump.existsSync();

    H8Cpu boot() {
      final cpu = H8Cpu();
      cpu.attachKeypad(Keypad());
      cpu.attachEeprom(I2cEeprom());
      loadRawBinary(machineDump.readAsBytesSync(), 0, cpu.mem.poke);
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

    /// A machine ready to sew: shaft, foot down, winder away, pedal plugged
    /// in and let go, and a motor on the PWM.
    H8Cpu ready() {
      final cpu = boot();
      cpu.attachNeedle(NeedleShaft());
      cpu.attachPresserFoot(PresserFoot());
      cpu.attachBobbinWinder(BobbinWinder());
      cpu.attachFootControl(FootControl());
      cpu.attachMainMotor(MainMotor());
      cpu.presserFoot!.position = FootPosition.lowered;
      run(cpu, 40000000);
      return cpu;
    }

    /// The pulse of motor_brake_pulse, without the firmware.
    void pulse(H8Cpu cpu) {
      final v = cpu.mem.peek(MainMotor.interlockDr);
      cpu.writeB(MainMotor.interlockDr, v & ~0x04);
      cpu.writeB(MainMotor.interlockDr, v | 0x04);
    }

    /// The PWM at [demand], as main_motor_speed_set leaves it.
    void drive(H8Cpu cpu, int demand) {
      cpu.itu.channels[MainMotor.pwmChannel]
        ..gra = markFor(demand)
        ..grb = MainMotor.sewingPeriod
        ..running = true;
    }

    test('the interlock looks at the line when the pulse comes', () {
      final cpu = H8Cpu();
      cpu.attachKeypad(Keypad());
      cpu.attachNeedle(NeedleShaft());
      cpu.attachFootControl(FootControl());
      cpu.attachMainMotor(MainMotor());
      final m = cpu.mainMotor!, f = cpu.footControl!;
      var at = 0;
      bool turns() {
        final before = m.phase + 8 * m.stitches;
        m.tick(at += 20000000);
        return m.phase + 8 * m.stitches != before;
      }

      m.tick(at);
      drive(cpu, 0x19);
      pulse(cpu);
      expect(turns(), isFalse, reason: 'nobody is pressing anything');
      expect(m.refused, isTrue);

      f.zone = PedalZone.floor;
      expect(turns(), isFalse, reason: 'a press alone is not a pulse');
      pulse(cpu);
      expect(turns(), isTrue);
      f.zone = PedalZone.released;
      expect(turns(), isTrue, reason: 'once let, it runs on');
      pulse(cpu);
      expect(turns(), isFalse, reason: 'until a pulse finds the line down');

      final reverse = Keypad.panelKeys.firstWhere((k) => k.code == 0x7B);
      cpu.keypad!.setDown(reverse, true);
      pulse(cpu);
      cpu.keypad!.setDown(reverse, false);
      expect(turns(), isTrue, reason: 'the reverse button is as good');

      // At no speed it stands, and needs no new press...
      drive(cpu, 0);
      expect(turns(), isFalse);
      drive(cpu, 0x19);
      expect(turns(), isTrue);
      // ...but the brake left on ends it.
      cpu.writeB(0xFFFFC7, 0x01);
      expect(turns(), isTrue, reason: 'for a moment it does not');
      turns();
      cpu.writeB(0xFFFFC7, 0x00);
      expect(turns(), isFalse);

      // With no foot control nothing says who is pressing what.
      cpu.detachFootControl();
      pulse(cpu);
      expect(turns(), isTrue);
    });

    test('the shaft stands still until the firmware asks for speed', () {
      final cpu = ready();
      expect(cpu.peekBus(speedOut), 0,
          reason: 'nothing has asked the motor for anything');
      expect(cpu.mainMotor!.turning, isFalse);
      final was = cpu.peekBus(needleCode);
      run(cpu, 5000000);
      expect(cpu.peekBus(needleCode), was,
          reason: 'and a motor that is not turning does not move the needle');
    }, skip: have ? false : 'needs the machine dump');

    test('a press of the pedal steps the shaft to a stopping place', () {
      // From rest the pedal gives a single step, not a seam: MOTOR_MODE 3
      // in main_motor_service arms at H'06 or H'01 and brakes at H'04 or
      // H'02, and MOTOR_MODE 4 then holds until the pedal comes back up.
      // That is the needle up/down the panel button also does.
      //
      // PEDAL_FLAGS bit 5 has to come down first. With a module attached
      // and no job running the bit is up, and pedal_scan then ignores every
      // non-zero zone outright -- the module has the machine.
      final cpu = ready();
      expect(cpu.peekBus(needleCode), NeedlePosition.up.code,
          reason: 'an attached motor adopts the shaft where it already is');

      final landed = <int>[];
      for (var press = 0; press < 3; press++) {
        cpu.mem.poke(0xFFFEC4, cpu.peekBus(0xFFFEC4) & ~0x20);
        cpu.footControl!.zone = PedalZone.floor;
        run(cpu, 12000000);
        cpu.footControl!.zone = PedalZone.released;
        run(cpu, 8000000);
        landed.add(cpu.peekBus(needleCode));
      }

      expect(cpu.mainMotor!.turning, isFalse,
          reason: 'a single step ends with the motor braked, not running');
      // H'04 and H'02 are the two the hunt fires on. H'06 passes the stop
      // check too, but it is an arming code and not a landing one.
      for (final code in landed) {
        expect([0x04, 0x02], contains(code),
            reason: 'it stops where the hunt fires, not anywhere: '
                '${landed.map((c) => c.toRadixString(16)).join(",")}');
      }
    }, skip: have ? false : 'needs the machine dump');

    test('held in, the reverse key sews, and the firmware sees the shaft',
        () {
      // Continuous sewing wants PEDAL_MODE 3 to 5, which from rest only the
      // reverse key's hold gives -- see foot_control_test.dart. The two
      // module flags are poked for the same reason they are there.
      final cpu = ready();
      cpu.mem.poke(0xFFFEC4, (cpu.peekBus(0xFFFEC4) | 0x01) & ~0x20);
      run(cpu, 1000000);
      final reverse = Keypad.panelKeys.firstWhere((k) => k.code == 0x7B);
      cpu.keypad!.setDown(reverse, true);
      for (var i = 0; i < 8 && cpu.peekBus(0xFFFEC3) != 0x05; i++) {
        run(cpu, 2000000);
      }
      cpu.keypad!.setDown(reverse, false);
      run(cpu, 2000000);

      expect(cpu.peekBus(motorMode), 0x01, reason: 'running, not braking');
      expect(cpu.peekBus(speedOut), greaterThanOrEqualTo(0x19),
          reason: 'the firmware is asking for real speed');
      expect(cpu.mainMotor!.turning, isTrue);

      final seen = <int>{};
      final before = cpu.mainMotor!.stitches;
      for (var i = 0; i < 40; i++) {
        run(cpu, 500000);
        seen.add(cpu.peekBus(needleCode));
      }
      expect(cpu.mainMotor!.stitches, greaterThan(before));
      expect(seen.length, greaterThan(4),
          reason: 'H\'FFFEC0 should walk its phases, not sit still');
    }, skip: have ? false : 'needs the machine dump');

    test('a stitch gets timed, which only the right order can do', () {
      // H'114DD8 is written by sew_position_sense and only on the step from
      // phase H'05 to phase H'01. Getting a number out of it is the
      // firmware itself confirming that the order puts those two next to
      // each other and that the shaft is slow enough to be sampled.
      final cpu = ready();
      cpu.mem.poke(0xFFFEC4, (cpu.peekBus(0xFFFEC4) | 0x01) & ~0x20);
      run(cpu, 1000000);
      final reverse = Keypad.panelKeys.firstWhere((k) => k.code == 0x7B);
      cpu.keypad!.setDown(reverse, true);
      for (var i = 0; i < 8 && cpu.peekBus(0xFFFEC3) != 0x05; i++) {
        run(cpu, 2000000);
      }
      cpu.keypad!.setDown(reverse, false);
      cpu.mem.poke(stitchTime, 0);
      cpu.mem.poke(stitchTime + 1, 0);
      run(cpu, 20000000);

      final ms = (cpu.peekBus(stitchTime) << 8) | cpu.peekBus(stitchTime + 1);
      expect(ms, greaterThan(0), reason: 'the stitch was never timed');
      // One revolution at the demand the firmware settled on. A millisecond
      // either side is the sampling.
      final want = 60000 / cpu.mainMotor!.stitchesPerMinute;
      expect(ms, closeTo(want, 3),
          reason: 'the time it measured should be the revolution it took');
    }, skip: have ? false : 'needs the machine dump');

    test('the winder engaged leaves the needle where it stands', () {
      final cpu = ready();
      cpu.bobbinWinder!.position = WinderPosition.engaged;
      cpu.footControl!.zone = PedalZone.floor;
      run(cpu, 20000000);
      expect(cpu.peekBus(motorMode), 0x05, reason: 'winding');
      final was = cpu.peekBus(needleCode);
      run(cpu, 20000000);
      expect(cpu.peekBus(needleCode), was,
          reason: 'winding turns the motor with the handwheel declutched');
      expect(cpu.mainMotor!.stitches, 0);
    }, skip: have ? false : 'needs the machine dump');
  });
}
