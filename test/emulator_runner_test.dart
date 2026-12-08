import 'dart:async';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/condition.dart';
import 'package:sim_h83003/emulator_runner.dart';
import 'package:sim_h83003/flash.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/main_motor.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';
import 'package:sim_h83003/sparse_memory.dart';
import 'package:sim_h83003/undo.dart';

import '../tool/cpu_benchmark.dart';

void main() {
  test('bulk memory copies wrap and retain sparse and logging semantics', () {
    final memory = SparseMemory();
    expect(memory.readRange(0xFFFFFF, 3), [0, 0, 0]);
    expect(memory.allocatedBankCount, 0);
    memory.writeRange(0xFFFFFF, Uint8List.fromList([1, 2, 3]));
    expect(memory.readRange(0xFFFFFF, 3), [1, 2, 3]);
    memory.writeRange(0xFFFF, Uint8List.fromList([4, 5]));
    expect(memory.readRange(0xFFFF, 2), [4, 5]);
    memory
      ..undoLog = {}
      ..dirtyPages = {};
    memory.writeRange(0xFFFF, Uint8List.fromList([6, 7]));
    expect(memory.undoLog, {0xFFFF: 4, 0x10000: 5});
    expect(memory.dirtyPages, {0xFF, 0x100});
  });

  test(
    'worker matches headless execution, including DMA and profiling',
    () async {
      final runner = EmulatorRunner();
      addTearDown(runner.dispose);
      for (final workload in benchmarkWorkloads.take(4)) {
        final expected = createBenchmarkCpu(workload)..profiling = true;
        final actual = createBenchmarkCpu(workload)..profiling = true;
        runBenchmarkSteps(expected, 10000);
        final result = await runner.run(
          actual,
          targetHz: 0,
          screenBase: 0x40000,
          stepLimit: 10000,
          onFrame: (_) {},
        );
        expect(result.stop, EmulatorStop.limit);
        expect(benchmarkState(result.cpu), benchmarkState(expected));
        expect(
          Map.fromEntries(result.cpu.instrExecCount.nonZeroEntries()),
          Map.fromEntries(expected.instrExecCount.nonZeroEntries()),
        );
        expect(
          Map.fromEntries(result.cpu.dataAccessCount.nonZeroEntries()),
          Map.fromEntries(expected.dataAccessCount.nonZeroEntries()),
        );
      }
    },
  );

  test(
    'pause acknowledges exact state and the same isolate can resume',
    () async {
      final runner = EmulatorRunner();
      addTearDown(runner.dispose);
      final original = createBenchmarkCpu('ram')..undo = UndoJournal();
      var frames = 0;
      final result = await runner.run(
        original,
        targetHz: 0,
        screenBase: 0x40000,
        onFrame: (frame) {
          frames++;
          frame.applyTo(original);
          runner.pause();
        },
      );
      expect(result.stop, EmulatorStop.paused);
      expect(result.cpu.cycles, greaterThan(0));
      expect(result.cpu.undo!.isNotEmpty, isTrue);
      expect(runner.ownsMachine, isFalse);
      final count = frames;
      await Future<void>.delayed(const Duration(milliseconds: 40));
      expect(frames, count);
      final before = result.cpu.cycles;
      final resumed = await runner.run(
        result.cpu,
        targetHz: 0,
        screenBase: 0x40000,
        stepLimit: 4,
        onFrame: (_) {},
      );
      expect(resumed.cpu.cycles, before + 14);
      final state = benchmarkState(resumed.cpu);
      for (var i = 0; i < 4; i++) {
        resumed.cpu.stepBack();
      }
      expect(resumed.cpu.cycles, before);
      runBenchmarkSteps(resumed.cpu, 4);
      expect(benchmarkState(resumed.cpu), state);
    },
  );

  test('live inputs are delivered before acknowledged pause', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('alu')..attachKeypad(Keypad());
    final reverse = Keypad.panelKeys.firstWhere(
      (key) => key.wiring == KeyWiring.pin,
    );
    final result = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {
        runner
          ..input(const SetAnalogInput(4, 0x9A))
          ..input(SetPanelKeys({reverse.code}, {reverse.code}))
          ..input(const TurnPanelKnob(0, 3))
          ..input(const SetInputPin(0xFFFFCE, 1, true))
          ..input(const SetExternalInput(0x080000, 0x5A))
          ..input(const ReceiveSciBytes(1, [1, 2, 3]))
          ..pause();
      },
    );
    expect(result.cpu.keypad!.latched, {reverse.code});
    expect(result.cpu.keypad!.knobs[0].pending, 3);
    expect(result.cpu.pinIsHigh(0xFFFFCE, 1), isTrue);
    expect(result.cpu.readB(0x080000), 0x5A);
    expect(result.cpu.sci1.rxQueue, [1, 2, 3]);
    result.cpu.writeB(0xFFFFE8, 0x24);
    result.cpu.adc.tick(result.cpu.cycles + 300);
    expect(result.cpu.adc.result8(4), 0x9A);
  });

  test('instruction and condition stops retain resume allowance', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('ram')..instrBreaks.add(0x1002);
    final first = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {},
    );
    expect(first.stop, EmulatorStop.instructionBreak);
    expect(first.cpu.pc, 0x1002);
    first.cpu.stopWhen = Condition.parse('pc == 1004');
    final second = await runner.run(
      first.cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {},
    );
    expect(second.stop, EmulatorStop.condition);
    expect(second.cpu.pc, 0x1004);
    final third = await runner.run(
      second.cpu,
      targetHz: 0,
      screenBase: 0x40000,
      stepLimit: 1,
      onFrame: (_) {},
    );
    expect(third.stop, EmulatorStop.limit);
    expect(third.cpu.pc, 0x1006);
  });

  test(
    'worker preserves live machine controls across pause and resume',
    () async {
      final runner = EmulatorRunner(native: true);
      addTearDown(runner.dispose);
      final cpu = createBenchmarkCpu('alu')
        ..attachNeedle(NeedleShaft())
        ..attachPresserFoot(PresserFoot())
        ..attachBobbinWinder(BobbinWinder())
        ..attachFootControl(FootControl())
        ..attachMainMotor(MainMotor());
      final result = await runner.run(
        cpu,
        targetHz: 0,
        screenBase: 0x40000,
        onFrame: (frame) {
          frame.applyTo(cpu);
          runner
            ..input(const SetNeedlePosition(NeedlePosition.down))
            ..input(const SetPresserFootPosition(FootPosition.lowered))
            ..input(const SetBobbinWinderPosition(WinderPosition.engaged))
            ..input(const SetFootControl(PedalZone.fast, false))
            ..pause();
        },
      );
      expect(result.stop, EmulatorStop.paused);
      expect(result.cpu.needle!.position, NeedlePosition.down);
      expect(result.cpu.needle!.code, 0);
      expect(result.cpu.presserFoot!.position, FootPosition.lowered);
      expect(result.cpu.bobbinWinder!.position, WinderPosition.engaged);
      expect(result.cpu.footControl!.zone, PedalZone.fast);
      expect(result.cpu.footControl!.pluggedIn, isFalse);
      final resumed = await runner.run(
        result.cpu,
        targetHz: 0,
        screenBase: 0x40000,
        stepLimit: 64,
        onFrame: (_) {},
      );
      expect(resumed.stop, EmulatorStop.limit);
      expect(resumed.cpu.needle!.code, 0);
      expect(
        resumed.cpu.readB(0x080000) & 0x1C,
        result.cpu.readB(0x080000) & 0x1C,
      );
      expect(resumed.cpu.adc.inputs[2], result.cpu.adc.inputs[2]);
      expect(resumed.nativeSteps, 64);
    },
  );

  test('worker frames mirror a turning motor and its needle sensors', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('alu')
      ..attachNeedle(NeedleShaft())
      ..attachMainMotor(MainMotor());
    cpu.itu.channels[4]
      ..gra = 0
      ..grb = MainMotor.sewingPeriod
      ..running = true;
    var sawMovement = false;
    final result = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (frame) {
        frame.applyTo(cpu);
        expect(cpu.mainMotor!.demand, greaterThan(0));
        expect(cpu.needle!.isDriven, isTrue);
        expect(cpu.needle!.code, cpu.mainMotor!.code);
        if (cpu.mainMotor!.stitches > 0) {
          sawMovement = true;
          runner.pause();
        }
      },
    );
    expect(result.stop, EmulatorStop.paused);
    expect(sawMovement, isTrue);
    expect(result.cpu.mainMotor!.stitches, greaterThan(0));
  });

  test('live worker pacing rebases after running flat out', () async {
    final runner = EmulatorRunner(native: true);
    addTearDown(runner.dispose);
    int? before;
    var frames = 0;
    final wall = Stopwatch();
    final result = await runner.run(
      createBenchmarkCpu('alu'),
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (frame) {
        final cycles = frame.state[10];
        frames++;
        if (frames == 1) {
          runner.input(const SetTargetHz(1000));
        } else if (frames == 2) {
          before = cycles;
          wall.start();
        } else if (frames >= 12) {
          expect(
            cycles - before!,
            inInclusiveRange(1, wall.elapsedMilliseconds + 256),
          );
          runner.pause();
        }
      },
    );
    expect(result.stop, EmulatorStop.paused);
  });

  test(
    'host closures are detached, and in-flight device state survives',
    () async {
      final runner = EmulatorRunner();
      addTearDown(runner.dispose);
      final cpu = createBenchmarkCpu('alu');
      final unsendable = StreamController<int>.broadcast();
      addTearDown(unsendable.close);
      cpu.sci0.onTransmit = unsendable.add;
      final eeprom = I2cEeprom()..onCommit = () => unsendable.add(1);
      cpu.attachEeprom(eeprom);
      final flash = JedecFlash.forRegion(artista180Flash.first);
      cpu.attachFlash(flash);
      cpu.writeB(0x5555, 0xAA); // Stop halfway through the unlock sequence.
      final result = await runner.run(
        cpu,
        targetHz: 0,
        screenBase: 0x40000,
        stepLimit: 1,
        onFrame: (_) {},
      );
      expect(cpu.sci0.onTransmit, unsendable.add);
      expect(cpu.eeprom!.onCommit, isNotNull);
      result.cpu.writeB(0x2AAA, 0x55);
      result.cpu.writeB(0x5555, 0x90);
      expect(result.cpu.readB(0), flash.manufacturerId);
      expect(result.cpu.eeprom!.data, eeprom.data);
    },
  );

  test('pause can be requested while the isolate is still starting', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final run = runner.run(
      createBenchmarkCpu('alu'),
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {},
    );
    runner.pause();
    expect((await run).stop, EmulatorStop.paused);
  });

  test('data breakpoints stop after the responsible instruction', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('ram');
    cpu.er[0] = 0x1234;
    cpu.dataBreaks.add(0x40000);
    final result = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {},
    );
    expect(result.stop, EmulatorStop.dataBreak);
    expect(result.cpu.pc, 0x1002);
    expect(result.cpu.breakPc, 0x1000);
    expect(result.cpu.breakAddr, 0x40000);
    expect(result.cpu.mem.readRange(0x40000, 2), [0x12, 0x34]);
  });

  test('view updates do not allocate an unwritten framebuffer', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final mirror = createBenchmarkCpu('alu');
    final result = await runner.run(
      mirror,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (frame) {
        frame.applyTo(mirror);
        expect(mirror.mem.isAllocated(0x40000), isFalse);
        runner.pause();
      },
    );
    expect(result.stop, EmulatorStop.paused);
    expect(result.cpu.mem.isAllocated(0x40000), isFalse);
  });

  test('command errors return the machine with an explicit failure', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('alu')..attachKeypad(Keypad());
    final result = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) => runner.input(const TurnPanelKnob(99, 1)),
    );
    expect(result.stop, EmulatorStop.error);
    expect(result.error, contains('RangeError'));
    expect(runner.ownsMachine, isFalse);
  });

  test('disposing during startup completes the outstanding request', () async {
    final runner = EmulatorRunner();
    final run = runner.run(
      createBenchmarkCpu('alu'),
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {},
    );
    final check = expectLater(run, throwsStateError);
    runner.dispose();
    await check;
  });

  test('inputs crossing the pause barrier are retained exactly once', () async {
    final runner = EmulatorRunner();
    addTearDown(runner.dispose);
    final cpu = createBenchmarkCpu('alu')..attachKeypad(Keypad());
    final result = await runner.run(
      cpu,
      targetHz: 0,
      screenBase: 0x40000,
      onFrame: (_) {
        runner.pause();
        runner.input(const ReceiveSciBytes(1, [0x55, 0xAA]));
        runner.input(const TurnPanelKnob(0, 3));
      },
    );
    expect(result.stop, EmulatorStop.paused);
    expect(result.cpu.sci1.rxQueue, [0x55, 0xAA]);
    expect(result.cpu.keypad!.knobs[0].pending, 3);
  });
}
