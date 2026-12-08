import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/condition.dart';
import 'package:sim_h83003/emulator_runner.dart';
import 'package:sim_h83003/flash.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/main_motor.dart';
import 'package:sim_h83003/native_cpu.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';
import 'package:sim_h83003/undo.dart';

import '../tool/cpu_benchmark.dart';

void main() {
  test(
    'firmware debounces and releases touch identically with native execution',
    () {
      final imageFile = File(
        'bernina_artista180${Platform.pathSeparator}Bernina180_20260816.bin',
      );
      if (!imageFile.existsSync()) {
        markTestSkipped('firmware dump not present');
        return;
      }
      final image = imageFile.readAsBytesSync();
      H8Cpu create() {
        final cpu = createBenchmarkCpu('firmware', image: image)
          ..attachKeypad(Keypad())
          ..ccr = H8Flag.i
          ..pc = 0x1000;
        cpu.er[7] = 0xFFFC00;
        cpu.mem.writeRange(0x11A800, Uint8List(16));
        cpu.mem.poke(0xFFFEF7, 0);
        cpu.mem.writeRange(
          0x1000,
          Uint8List.fromList([
            // Publish converted samples as the firmware's analog scan does.
            0x28, 0xE0, // MOV.B @ADDRAH:8,R0L
            0x6A, 0xA8, 0x00, 0x11, 0xA2, 0x51,
            0x28, 0xE2, // MOV.B @ADDRBH:8,R0L
            0x6A, 0xA8, 0x00, 0x11, 0xA2, 0x52,
            0x5E, 0x20, 0x90, 0x1A, // JSR key_scan_step
            0x40, 0xEA, // BRA back to the ADC reads
          ]),
        );
        cpu.writeB(0xFFFFE8, 0x37); // Scan all eight analog inputs.
        return cpu;
      }

      final actual = create(), expected = create();
      final native = NativeCpu(actual);
      addTearDown(native.dispose);
      for (final (x, y) in [
        (0, 0),
        (0xA0, 0xB0),
        (0, 0),
        (0x78, 0x20),
        (0, 0),
      ]) {
        for (final cpu in [actual, expected]) {
          for (final channel in [1, 5]) {
            cpu.adc.setInput8(channel, x);
          }
          for (final channel in [0, 4]) {
            cpu.adc.setInput8(channel, y);
          }
        }
        runBenchmarkSteps(actual, 100000, native: native);
        runBenchmarkSteps(expected, 100000);
        expect(actual.mem.peek(0xFFFED9), x);
        expect(actual.mem.peek(0xFFFEDA), y);
        expect(benchmarkState(actual), benchmarkState(expected));
      }
      expect(native.executedSteps, greaterThan(0));
    },
  );

  test('firmware agrees with flash, panel and EEPROM models attached', () {
    final imageFile = File(
      'bernina_artista180${Platform.pathSeparator}Bernina180_20260816.bin',
    );
    if (!imageFile.existsSync()) {
      markTestSkipped('firmware dump not present');
      return;
    }
    final image = imageFile.readAsBytesSync();
    H8Cpu create() {
      final cpu = createBenchmarkCpu('firmware', image: image)
        ..externalFetchStates = 1
        ..attachKeypad(Keypad())
        ..attachEeprom(I2cEeprom())
        ..attachNeedle(NeedleShaft())
        ..attachPresserFoot(PresserFoot())
        ..attachBobbinWinder(BobbinWinder())
        ..attachFootControl(FootControl())
        ..attachMainMotor(MainMotor());
      for (final region in artista180Flash) {
        cpu.attachFlash(JedecFlash.forRegion(region));
      }
      return cpu;
    }

    final actual = create(), expected = create();
    final native = NativeCpu(actual);
    addTearDown(native.dispose);
    runBenchmarkSteps(actual, 1000000, native: native);
    runBenchmarkSteps(expected, 1000000);
    expect(benchmarkState(actual), benchmarkState(expected));
    expect(actual.eeprom!.data, expected.eeprom!.data);
    expect(actual.sci0.txLog, expected.sci0.txLog);
    expect(actual.sci1.txLog, expected.sci1.txLog);
    expect(actual.mainMotor!.phase, expected.mainMotor!.phase);
    expect(actual.mainMotor!.stitches, expected.mainMotor!.stitches);
    expect(actual.needle!.code, expected.needle!.code);
    expect(native.executedSteps, greaterThan(0));
  });

  test(
    'native RAM moves preserve aliases, alignment, dirty pages and sparsity',
    () {
      H8Cpu create() {
        final cpu = H8Cpu()
          ..ccr = H8Flag.i
          ..pc = 0x1000;
        final code = [
          0x01, 0x00, 0x69, 0xA0, // MOV.L ER0,@ER2
          0x01, 0x00, 0x69, 0x21, // MOV.L @ER2,ER1
          0x01, 0x00, 0x6D, 0xF1, // PUSH.L ER1
          0x01, 0x00, 0x6D, 0x73, // POP.L ER3
          0x6F, 0xA0, 0x00, 0x03, // MOV.W R0,@(3,ER2)
          0x6E, 0x2C, 0x00, 0x03, // MOV.B @(3,ER2),R4L
        ];
        code.addAll([0x40, (-code.length - 2) & 255]);
        cpu.mem.writeRange(0x1000, Uint8List.fromList(code));
        cpu.er[0] = 0x89ABCDEF;
        cpu.er[2] = 0x4FFFF;
        cpu.er[7] = 0xFFFE00;
        cpu.mem.allocate(0x40000);
        cpu.mem.allocate(0x50000);
        cpu.mem.dirtyPages = {};
        return cpu;
      }

      final actual = create(), expected = create();
      final native = NativeCpu(actual);
      addTearDown(native.dispose);
      runBenchmarkSteps(actual, 8193, native: native);
      runBenchmarkSteps(expected, 8193);
      expect(benchmarkState(actual), benchmarkState(expected));
      expect(actual.mem.dirtyPages, expected.mem.dirtyPages);
      expect(actual.mem.dirtyPages, containsAll([0x4FF, 0x500, 0xFFFD]));
      expect(native.executedSteps, 8193);
    },
  );

  test('device and mirrored-flash windows are never plain native RAM', () {
    final cpu = H8Cpu()
      ..ccr = H8Flag.i
      ..attachKeypad(Keypad())
      ..attachFlash(JedecFlash(base: 0x200000, size: 0x8000, decodes: 0x20000));
    cpu.externalInputs.first.value = 0x5A;
    cpu.mem.writeRange(0x1000, Uint8List.fromList([0x68, 0x28]));
    final native = NativeCpu(cpu);
    addTearDown(native.dispose);
    for (final address in [
      Keypad.latchBase,
      0x080000,
      0x200000,
      0x210000,
      0xFFFFB4,
    ]) {
      cpu.pc = 0x1000;
      cpu.er[2] = address;
      final value = cpu.readB(address);
      expect(native.run(1), 0);
      cpu.step();
      expect(cpu.rd8(8), value);
    }
    cpu.pc = 0x1000;
    cpu.er[2] = 0x200000;
    cpu.mem.poke(0x200000, 0x33);
    cpu.mem.poke(0x1001, 0xA8);
    expect(native.run(1), 0);
    cpu.step();
    expect(cpu.mem.peek(0x200000), 0x33);
  });

  test('a new RAM bank allocates in Dart and then joins native batches', () {
    final cpu = createBenchmarkCpu('ram')..er[2] = 0x50000;
    final expected = createBenchmarkCpu('ram')..er[2] = 0x50000;
    final native = NativeCpu(cpu);
    addTearDown(native.dispose);
    expect(cpu.mem.isAllocated(0x50000), isFalse);
    runBenchmarkSteps(cpu, 4096, native: native);
    runBenchmarkSteps(expected, 4096);
    expect(benchmarkState(cpu), benchmarkState(expected));
    expect(cpu.mem.isAllocated(0x50000), isTrue);
    expect(native.executedSteps, greaterThan(4000));
  });

  test(
    'native register bit operations preserve flags and register aliases',
    () {
      final actual = H8Cpu()..externalFetchStates = 1;
      final expected = H8Cpu()..externalFetchStates = 1;
      final native = NativeCpu(actual);
      addTearDown(native.dispose);
      for (final op in [
        0x60,
        0x61,
        0x62,
        0x63,
        0x67,
        0x70,
        0x71,
        0x72,
        0x73,
        0x74,
        0x75,
        0x76,
        0x77,
      ]) {
        for (var operand = 0; operand <= 0xFF; operand++) {
          if (op >= 0x70 && op <= 0x73 && operand >= 0x80) continue;
          final bytes = Uint8List.fromList([op, operand]);
          actual.mem.writeRange(0x1000, bytes);
          expected.mem.writeRange(0x1000, bytes);
          for (final pattern in [0, 0xFFFFFFFF, 0xA55A3CC3]) {
            for (final flags in [0, 0xFF]) {
              actual.pc = expected.pc = 0x1000;
              actual.ccr = expected.ccr = flags;
              actual.cycles = expected.cycles = 0;
              for (var r = 0; r < 8; r++) {
                actual.er[r] = expected.er[r] = pattern ^ (r * 0x01010101);
              }
              final reason =
                  '${op.toRadixString(16)} '
                  '${operand.toRadixString(16)}, pattern $pattern, CCR $flags';
              expect(native.run(1), 1, reason: reason);
              expected.step();
              expect(
                [...actual.er, actual.pc, actual.ccr, actual.cycles],
                [...expected.er, expected.pc, expected.ccr, expected.cycles],
                reason: reason,
              );
            }
          }
        }
      }
    },
  );

  test('native batches retain firmware-style status bit polling loops', () {
    H8Cpu create() {
      final cpu = H8Cpu()
        ..pc = 0x1000
        ..ccr = H8Flag.i
        ..externalFetchStates = 1;
      cpu.mem.poke(0x114DCF, 0x80);
      cpu.mem.writeRange(
        0x1000,
        Uint8List.fromList([
          0x6A, 0x2E, 0x00, 0x11, 0x4D, 0xCF, // MOV.B @114DCF:24,R6L
          0x73, 0x7E, // BTST #7,R6L
          0x46, 0xF6, // BNE loop
          0x73, 0x4E, // BTST #4,R6L
          0x47, 0xF2, // BEQ loop
          0x40, 0xF0, // BRA loop
        ]),
      );
      return cpu;
    }

    final actual = create(), expected = create();
    final native = NativeCpu(actual);
    addTearDown(native.dispose);
    for (final value in [0x80, 0, 0x10]) {
      actual.mem.poke(0x114DCF, value);
      expected.mem.poke(0x114DCF, value);
      expect(native.run(4096), 4096);
      runBenchmarkSteps(expected, 4096);
      expect(benchmarkState(actual), benchmarkState(expected));
    }
  });

  test('native decoding agrees with Dart for every first instruction word', () {
    final actual = H8Cpu()
      ..externalFetchStates = 1
      ..externalDataStates = 2;
    final expected = H8Cpu()
      ..externalFetchStates = 1
      ..externalDataStates = 2;
    final native = NativeCpu(actual);
    addTearDown(native.dispose);
    final random = Random(83003);
    var supported = 0;
    for (var word = 0; word <= 0xFFFF; word++) {
      final bytes = Uint8List.fromList([
        word >> 8,
        word & 255,
        random.nextInt(256),
        random.nextInt(256),
        random.nextInt(256),
        random.nextInt(256),
      ]);
      actual.mem.writeRange(0x1000, bytes);
      expected.mem.writeRange(0x1000, bytes);
      actual.pc = expected.pc = 0x1000 | (word & 1);
      actual.ccr = expected.ccr = random.nextInt(256);
      actual.cycles = expected.cycles = 1234;
      for (var r = 0; r < 8; r++) {
        actual.er[r] = expected.er[r] =
            (random.nextInt(65536) << 16) | random.nextInt(65536);
      }
      final count = native.run(1);
      if (count > 0) {
        supported++;
        expected.step();
        expect(
          expected.halted,
          isFalse,
          reason: 'word ${word.toRadixString(16)}',
        );
      }
      expect(
        [...actual.er, actual.pc, actual.ccr, actual.cycles],
        [...expected.er, expected.pc, expected.ccr, expected.cycles],
        reason: 'word ${word.toRadixString(16)}, native steps $count',
      );
    }
    expect(supported, greaterThan(32768));
  }, timeout: const Timeout(Duration(minutes: 3)));

  test(
    'native wait states preserve RAM boundaries and peripheral deadlines',
    () {
      for (final address in [0x40000, 0xFFFD0E, 0xFFFD10, 0xFFFF0E]) {
        H8Cpu create() {
          final cpu = createBenchmarkCpu('ram')
            ..externalFetchStates = 1
            ..externalDataStates = 2;
          cpu.er[2] = address;
          cpu.mem.allocate(address);
          cpu.writeB(0xFFFF6A, 0);
          cpu.writeB(0xFFFF6B, 32);
          cpu.writeB(0xFFFF64, 0x21);
          cpu.writeB(0xFFFF60, 1);
          return cpu;
        }

        final actual = create(), expected = create();
        final native = NativeCpu(actual);
        addTearDown(native.dispose);
        runBenchmarkSteps(actual, 4096, native: native);
        runBenchmarkSteps(expected, 4096);
        expect(
          benchmarkState(actual),
          benchmarkState(expected),
          reason: address.toRadixString(16),
        );
        expect(native.executedSteps, greaterThan(0));
      }
    },
  );

  test('native idle motor and stopped timer baselines match Dart', () {
    H8Cpu create() => createBenchmarkCpu('alu')
      ..externalFetchStates = 1
      ..attachNeedle(NeedleShaft())
      ..attachMainMotor(MainMotor());
    final actual = create(), expected = create();
    final native = NativeCpu(actual);
    addTearDown(native.dispose);
    runBenchmarkSteps(actual, 4096, native: native);
    runBenchmarkSteps(expected, 4096);
    expect(benchmarkState(actual), benchmarkState(expected));
    expect(native.executedSteps, 4096);
    for (final cpu in [actual, expected]) {
      final channel = cpu.itu.channels[4];
      channel
        ..gra = 0
        ..grb = MainMotor.sewingPeriod
        ..running = true;
    }
    expect(native.run(64), 0);
    runBenchmarkSteps(actual, 20000, native: native);
    runBenchmarkSteps(expected, 20000);
    expect(benchmarkState(actual), benchmarkState(expected));
    expect(actual.mainMotor!.phase, expected.mainMotor!.phase);
    expect(actual.mainMotor!.stitches, expected.mainMotor!.stitches);
    expect(actual.needle!.code, expected.needle!.code);
    expect(actual.adc.inputs, expected.adc.inputs);
  });

  test('native batches retain exact timer, SCI and ADC event boundaries', () {
    H8Cpu create() {
      final cpu = createBenchmarkCpu('alu');
      cpu.writeB(0xFFFF6A, 0);
      cpu.writeB(0xFFFF6B, 32);
      cpu.writeB(0xFFFF64, 0x21);
      cpu.writeB(0xFFFF60, 1);
      cpu.writeB(0xFFFFB1, 0);
      cpu.writeB(0xFFFFB2, 0x30);
      cpu.sci0.receive([0x55, 0xAA]);
      cpu.writeB(0xFFFFB3, 0x42);
      cpu.writeB(0xFFFFB4, 0);
      cpu.adc.setInput8(0, 0x90);
      cpu.writeB(0xFFFFE8, 0x30);
      return cpu;
    }

    final actual = create(), expected = create();
    final native = NativeCpu(actual);
    addTearDown(native.dispose);
    for (final budget in [1, 63, 64, 65, 1024, 10000]) {
      runBenchmarkSteps(actual, budget, native: native);
      runBenchmarkSteps(expected, budget);
      expect(benchmarkState(actual), benchmarkState(expected));
      expect(actual.sci0.txLog, expected.sci0.txLog);
    }
    expect(native.executedSteps, greaterThan(0));
  });

  test(
    'unmasked timer interrupts enter and return at the same instruction',
    () {
      H8Cpu create() {
        final cpu = createBenchmarkCpu('alu')..ccr = 0;
        cpu.writeL(24 * 4, 0x2000);
        cpu.mem.writeRange(
          0x2000,
          Uint8List.fromList([
            0xFA, 0xF8, // MOV.B #F8,R2L
            0x3A, 0x67, // MOV.B R2L,@TSR0:8
            0x0A, 0x0B, // INC.B R3L
            0x56, 0x70, // RTE
          ]),
        );
        cpu.writeB(0xFFFF6A, 0);
        cpu.writeB(0xFFFF6B, 100);
        cpu.writeB(0xFFFF64, 0x20);
        cpu.writeB(0xFFFF66, 1);
        cpu.writeB(0xFFFF60, 1);
        return cpu;
      }

      final actual = create(), expected = create();
      final native = NativeCpu(actual);
      addTearDown(native.dispose);
      runBenchmarkSteps(actual, 10000, native: native);
      runBenchmarkSteps(expected, 10000);
      expect(benchmarkState(actual), benchmarkState(expected));
      expect(actual.rd8(11), isNot(0));
      expect(native.executedSteps, greaterThan(0));
    },
  );

  test('interrupts, DMA, history and debugger modes retain the Dart path', () {
    final cpu = createBenchmarkCpu('alu');
    final native = NativeCpu(cpu);
    addTearDown(native.dispose);
    cpu.undo = UndoJournal();
    expect(native.run(64), 0);
    cpu.undo = null;
    cpu.stopWhen = Condition.parse('cycles > #0');
    expect(native.run(64), 0);
    cpu.stopWhen = null;
    cpu.instrBreaks.add(cpu.pc + 2);
    expect(native.run(64), 0);
    cpu.instrBreaks.clear();
    cpu.profiling = true;
    expect(native.run(64), 0);
    cpu.profiling = false;
    cpu.ccr = 0;
    cpu.sci0.scr = 0x80;
    expect(native.run(64), 0);
    cpu.sci0.scr = 0;
    expect(native.run(64), 64);
    final dma = createBenchmarkCpu('dma');
    final dmaNative = NativeCpu(dma);
    addTearDown(dmaNative.dispose);
    runBenchmarkSteps(dma, 1024, native: dmaNative);
    expect(dmaNative.executedSteps, 0);
    expect(dma.dmac.transferCount, greaterThan(0));
  });

  test('shared instructions follow writes, clear and address wrap', () {
    final cpu = createBenchmarkCpu('alu');
    final native = NativeCpu(cpu);
    expect(native.run(1), 1);
    cpu.pc = 0x1000;
    cpu.mem.writeRange(0x1000, Uint8List.fromList([0xF8, 0x42]));
    expect(native.run(1), 1);
    expect(cpu.rd8(8), 0x42);
    cpu.mem.clear();
    cpu.pc = 0x1000;
    expect(native.run(1), 1);
    expect(cpu.pc, 0x1002);
    cpu.pc = 0xFFFFFE;
    expect(native.run(1), 1);
    expect(cpu.pc, 0);
    native.dispose();
    expect(cpu.mem.hasExternalBacking, isFalse);
    expect(() => native.run(1), throwsStateError);
  });

  test(
    'worker native batches survive pause, return and subsequent runs',
    () async {
      final runner = EmulatorRunner(native: true);
      addTearDown(runner.dispose);
      var cpu = createBenchmarkCpu('alu');
      final expected = createBenchmarkCpu('alu');
      for (var pass = 0; pass < 2; pass++) {
        final result = await runner.run(
          cpu,
          targetHz: 0,
          screenBase: 0x40000,
          stepLimit: 10000,
          onFrame: (_) {},
        );
        cpu = result.cpu;
        runBenchmarkSteps(expected, 10000);
        expect(result.nativeSteps, 10000);
        expect(cpu.mem.hasExternalBacking, isFalse);
        expect(benchmarkState(cpu), benchmarkState(expected));
      }
      final paused = await runner.run(
        cpu,
        targetHz: 0,
        screenBase: 0x40000,
        onFrame: (_) => runner.pause(),
      );
      expect(paused.stop, EmulatorStop.paused);
      expect(paused.nativeSteps, greaterThan(0));
      expect(paused.cpu.mem.hasExternalBacking, isFalse);
    },
  );
}
