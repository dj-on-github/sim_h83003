// ignore_for_file: avoid_print -- command-line tool; stdout is the UI.
//
// Headless, fixed-work CPU benchmarks. Compile with `dart compile exe` for
// performance comparisons; setup, warm-up and checksums are outside timing.
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/emulator_runner.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/undo.dart';
import 'package:sim_h83003/native_cpu.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/main_motor.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';

const benchmarkWorkloads = [
  'alu',
  'ram',
  'peripherals',
  'dma',
  'firmware',
  'sewing',
];
const _usage = '''
Usage: cpu_benchmark [--workload alu|ram|peripherals|dma|firmware|sewing|all]
  [--steps N] [--samples N] [--warmup N] [--image FILE]
  [--profile] [--history] [--worker] [--native] [--output FILE]

Defaults: all synthetic workloads, 1000000 steps, 5 samples, 1 warm-up.
--image adds firmware from reset (raw binary loaded at address zero).
--workload firmware requires --image. Warm-ups use fresh machines.
--workload sewing requires --image and prepares continuous sewing using the
reverse key, with the motor, shaft, pedal, foot and winder attached.
Sewing setup runs outside timing and is not included by --workload all.
Rates count step() calls, including interrupt entry and sleeping ticks,
not necessarily retired instructions. An illegal halt fails the benchmark.
--worker includes Run/Pause state transfers and display updates, and reports
pause acknowledgement time and maximum parent-isolate heartbeat gaps.
--native enables the hybrid C++ CPU accelerator (desktop only).
Build native AOT bundles with `dart build cli`, not `dart compile exe`.
''';

class BenchmarkOptions {
  BenchmarkOptions(List<String> args) {
    for (var i = 0; i < args.length; i++) {
      final arg = args[i];
      if (arg == '--profile') {
        profile = true;
      } else if (arg == '--history') {
        history = true;
      } else if (arg == '--worker') {
        worker = true;
      } else if (arg == '--native') {
        native = true;
      } else {
        if (!const {
          '--workload',
          '--steps',
          '--samples',
          '--warmup',
          '--image',
          '--output',
        }.contains(arg)) {
          throw FormatException('Unknown option: $arg');
        }
        if (++i == args.length) throw FormatException('Missing value for $arg');
        final value = args[i];
        switch (arg) {
          case '--workload':
            workload = value;
          case '--steps':
            steps = _count(value, arg, 1);
          case '--samples':
            samples = _count(value, arg, 1);
          case '--warmup':
            warmup = _count(value, arg, 0);
          case '--image':
            image = value;
          case '--output':
            output = value;
        }
      }
    }
    if (workload != 'all' && !benchmarkWorkloads.contains(workload)) {
      throw FormatException('Unknown workload: $workload');
    }
    if ((workload == 'firmware' || workload == 'sewing') && image == null) {
      throw FormatException('--workload $workload requires --image');
    }
  }

  String workload = 'all';
  int steps = 1000000;
  int samples = 5;
  int warmup = 1;
  String? image;
  String? output;
  bool profile = false;
  bool history = false;
  bool worker = false;
  bool native = false;

  static int _count(String text, String option, int minimum) {
    final value = int.tryParse(text);
    if (value == null || value < minimum) {
      throw FormatException('$option must be an integer >= $minimum');
    }
    return value;
  }

  List<String> get workloads => workload == 'all'
      ? [...benchmarkWorkloads.take(4), if (image != null) 'firmware']
      : [workload];
}

H8Cpu createBenchmarkCpu(String workload, {Uint8List? image}) {
  final cpu = H8Cpu();
  if (workload == 'firmware' || workload == 'sewing') {
    if (image == null || image.isEmpty || image.length > 0x1000000) {
      throw ArgumentError('Firmware must contain 1..16777216 bytes');
    }
    if (workload == 'sewing') {
      cpu.attachKeypad(Keypad());
      cpu.attachEeprom(I2cEeprom());
    }
    loadRawBinary(image, 0, cpu.mem.poke);
    if (workload == 'sewing') {
      final p4 = H8Cpu.ports.firstWhere((p) => p.name == '4');
      cpu.setPin(p4.drAddr, 7, true);
    }
    cpu.reset();
    if (workload == 'sewing') _prepareSewing(cpu);
    return cpu;
  }
  final List<int> code;
  switch (workload) {
    case 'alu':
      code = [
        0x08, 0x98, // ADD.B R1L,R0L
        0x0A, 0x09, // INC.B R1L
        0xA9, 0x80, // CMP.B #0x80,R1L
        0x46, 0xF8, // BNE loop
        0xF9, 0x00, // MOV.B #0,R1L
        0x40, 0xF4, // BRA loop
      ];
    case 'ram':
      code = [
        0x69, 0xA0, // MOV.W R0,@ER2
        0x69, 0x21, // MOV.W @ER2,R1
        0x0A, 0x00, // INC.B R0H
        0x40, 0xF8, // BRA loop
      ];
      cpu.er[2] = 0x40000;
      cpu.mem.allocate(0x40000);
    case 'peripherals':
      code = [
        0x28, 0x68, // MOV.B @TCNT0H:8,R0L
        0x29, 0x69, // MOV.B @TCNT0L:8,R1L
        0x2A, 0xB4, // MOV.B @SSR0:8,R2L
        0x40, 0xF8, // BRA loop
      ];
      cpu.writeB(0xFFFF60, 0x1F); // Run all five timer channels.
      cpu.writeB(0xFFFFB2, 0x30); // SCI0 transmit and receive enabled.
    case 'dma':
      code = [
        0x00, 0x00, // NOP
        0x40, 0xFC, // BRA loop
      ];
      cpu.mem.poke(0x40000, 0xA5);
      cpu.writeB(0xFFFF6A, 0);
      cpu.writeB(0xFFFF6B, 32); // GRA0: trigger every 32 cycles.
      cpu.writeB(0xFFFF64, 0x20); // Clear counter on GRA match.
      cpu.writeB(0xFFFF60, 1);
      cpu.writeB(0xFFFF21, 4); // MAR0A = 0x040000.
      cpu.writeB(0xFFFF25, 1); // One byte, reloaded in repeat mode.
      cpu.writeB(0xFFFF26, 0x10); // Destination = 0xFFFF10 (plain RAM).
      cpu.writeB(0xFFFF27, 0x90); // DTE | RPE; ITU0 match A trigger.
    default:
      throw ArgumentError.value(workload, 'workload');
  }
  for (var i = 0; i < code.length; i++) {
    cpu.mem.poke(0x1000 + i, code[i]);
  }
  cpu.pc = 0x1000;
  cpu.er[7] = 0xFFFE00;
  cpu.ccr = H8Flag.i;
  return cpu;
}

void _prepareSewing(H8Cpu cpu) {
  cpu.attachNeedle(NeedleShaft());
  cpu.attachPresserFoot(PresserFoot());
  cpu.attachBobbinWinder(BobbinWinder());
  cpu.attachFootControl(FootControl());
  cpu.attachMainMotor(MainMotor());
  cpu.presserFoot!.position = FootPosition.lowered;
  runBenchmarkSteps(cpu, 40000000);
  cpu.mem.poke(0xFFFEC4, (cpu.peekBus(0xFFFEC4) | 1) & ~0x20);
  runBenchmarkSteps(cpu, 1000000);
  final reverse = Keypad.panelKeys.firstWhere((k) => k.code == 0x7B);
  cpu.keypad!.setDown(reverse, true);
  for (var i = 0; i < 8 && cpu.peekBus(0xFFFEC3) != 5; i++) {
    runBenchmarkSteps(cpu, 2000000);
  }
  cpu.keypad!.setDown(reverse, false);
  runBenchmarkSteps(cpu, 2000000);
  if (!cpu.mainMotor!.turning || cpu.peekBus(0xFFFEC6) != 1) {
    throw StateError('Firmware did not enter continuous sewing');
  }
}

/// Fixed step budget, with no clock reads or logging in the hot loop.
int runBenchmarkSteps(H8Cpu cpu, int steps, {NativeCpu? native}) {
  final before = cpu.cycles;
  for (var i = 0; i < steps; i++) {
    final accelerated = native?.run((steps - i).clamp(1, 4096)) ?? 0;
    if (accelerated > 0) {
      i += accelerated - 1;
      continue;
    }
    cpu.step();
    if (cpu.halted && !cpu.sleeping) {
      throw StateError(
        'Halt after ${i + 1} steps at '
        '0x${cpu.pc.toRadixString(16)}: ${cpu.haltReason}',
      );
    }
    if (cpu.conditionHit || cpu.breakHit) {
      throw StateError('Unexpected debugger stop after ${i + 1} steps');
    }
  }
  return cpu.cycles - before;
}

/// Includes allocated-bank identity as well as contents. Never timed.
Map<String, Object> benchmarkState(H8Cpu cpu) {
  int hash(int value, int byte) => ((value ^ byte) * 0x01000193) & 0xFFFFFFFF;
  var memory = 0x811C9DC5;
  for (final (start, end) in cpu.mem.regions()) {
    for (var address = start; address < end; address += 0x10000) {
      memory = hash(memory, address >> 16);
      for (var offset = 0; offset < 0x10000; offset++) {
        memory = hash(memory, cpu.mem.peek(address + offset));
      }
    }
  }
  return {
    'state': cpu.saveState(),
    'memoryHash': memory.toRadixString(16).padLeft(8, '0'),
    'allocatedBanks': cpu.mem.allocatedBankCount,
    if (cpu.mainMotor case final motor?)
      'motor': {
        'phase': motor.phase,
        'stitches': motor.stitches,
        'demand': motor.demand,
        'duty': motor.duty,
        'code': motor.code,
        'needleCode': cpu.needle?.code,
        'pinDriven': {
          for (final entry in cpu.pinDriven.entries)
            '${entry.key}': entry.value,
        },
        'pinLevel': {
          for (final entry in cpu.pinLevel.entries) '${entry.key}': entry.value,
        },
      },
  };
}

Future<Map<String, Object>> measureBenchmark(
  String workload,
  BenchmarkOptions options,
  Uint8List? image,
) async {
  final times = <int>[];
  String? expectedState;
  Map<String, Object>? state;
  var cycles = 0;
  if (options.native && !NativeCpu.supported) {
    throw UnsupportedError('Native benchmarks require a desktop platform');
  }
  final runner = options.worker ? EmulatorRunner(native: options.native) : null;
  final heartbeatGaps = <int>[];
  final workerRates = <double>[];
  var pauseUs = 0;
  final nativeSteps = <int>[];
  H8Cpu create() {
    final cpu = createBenchmarkCpu(workload, image: image)
      ..profiling = options.profile;
    if (options.history) cpu.undo = UndoJournal()..limit = 200000;
    return cpu;
  }

  try {
    for (var sample = -options.warmup; sample < options.samples; sample++) {
      var cpu = create();
      final startCycles = cpu.cycles;
      final native = options.native && runner == null ? NativeCpu(cpu) : null;
      var lastHeartbeat = 0, maxGap = 0;
      final watch = Stopwatch()..start();
      Timer? heartbeat;
      if (runner == null) {
        try {
          cycles = runBenchmarkSteps(cpu, options.steps, native: native);
          if (sample >= 0 && native != null) {
            nativeSteps.add(native.executedSteps);
          }
        } finally {
          native?.dispose();
        }
      } else {
        heartbeat = Timer.periodic(const Duration(milliseconds: 4), (_) {
          final now = watch.elapsedMicroseconds;
          final gap = now - lastHeartbeat;
          if (gap > maxGap) maxGap = gap;
          lastHeartbeat = now;
        });
        try {
          final mirror = cpu;
          final result = await runner.run(
            cpu,
            targetHz: 0,
            screenBase: 0x40000,
            stepLimit: options.steps,
            onFrame: (frame) => frame.applyTo(mirror),
          );
          if (result.stop != EmulatorStop.limit) {
            throw StateError(
              'Worker stopped: ${result.stop}: ${result.error ?? result.cpu.haltReason}',
            );
          }
          cpu = result.cpu;
          cycles = cpu.cycles - startCycles;
          if (sample >= 0) workerRates.add(result.cyclesPerSecond);
          if (sample >= 0 && options.native) {
            nativeSteps.add(result.nativeSteps);
          }
        } finally {
          heartbeat.cancel();
        }
      }
      watch.stop();
      if (runner != null && lastHeartbeat > 0) {
        final finalGap = watch.elapsedMicroseconds - lastHeartbeat;
        if (finalGap > maxGap) maxGap = finalGap;
      }
      state = benchmarkState(cpu);
      final encoded = jsonEncode(state);
      if (expectedState != null && expectedState != encoded) {
        throw StateError('Non-deterministic final state for $workload');
      }
      expectedState = encoded;
      if (sample >= 0) {
        times.add(watch.elapsedMicroseconds);
        if (runner != null) heartbeatGaps.add(maxGap);
      }
    }
    if (runner != null) {
      Stopwatch? pause;
      final probe = await runner.run(
        create(),
        targetHz: 0,
        screenBase: 0x40000,
        onFrame: (_) {
          pause ??= Stopwatch()..start();
          runner.pause();
        },
      );
      final pauseWatch = pause;
      if (pauseWatch == null) {
        throw StateError('Worker produced no pause probe');
      }
      pauseWatch.stop();
      pauseUs = pauseWatch.elapsedMicroseconds;
      if (probe.stop != EmulatorStop.paused) {
        throw StateError('Pause probe stopped unexpectedly: ${probe.stop}');
      }
    }
  } finally {
    runner?.dispose();
  }
  final sorted = [...times]..sort();
  final middle = sorted.length ~/ 2;
  final median = sorted.length.isOdd
      ? sorted[middle].toDouble()
      : (sorted[middle - 1] + sorted[middle]) / 2;
  if (median <= 0) {
    throw StateError('Sample too short to time; increase --steps');
  }
  return {
    'workload': workload,
    'steps': options.steps,
    'cycles': cycles,
    'sampleMicroseconds': times,
    'medianMicroseconds': median,
    'stepsPerSecond': options.steps * 1e6 / median,
    'cyclesPerSecond': cycles * 1e6 / median,
    if (runner != null) ...{
      'workerCyclesPerSecond': workerRates,
      'maxHeartbeatGapMicroseconds': heartbeatGaps,
      'pauseMicroseconds': pauseUs,
    },
    'final': state!,
    if (options.native) 'nativeSteps': nativeSteps,
  };
}

Future<void> main(List<String> args) async {
  if (args.contains('--help')) {
    print(_usage);
    return;
  }
  try {
    final options = BenchmarkOptions(args);
    final image = options.image == null
        ? null
        : File(options.image!).readAsBytesSync();
    final results = [
      for (final workload in options.workloads)
        await measureBenchmark(workload, options, image),
    ];
    final report = {
      'schemaVersion': 1,
      'dartVersion': Platform.version,
      'executable': Platform.resolvedExecutable,
      'executableArguments': Platform.executableArguments,
      'operatingSystem': Platform.operatingSystem,
      'processors': Platform.numberOfProcessors,
      'image': options.image,
      'imageBytes': image?.length,
      'warmup': options.warmup,
      'profiling': options.profile,
      'history': options.history,
      'worker': options.worker,
      'native': options.native,
      'results': results,
    };
    if (options.output != null) {
      File(options.output!).writeAsStringSync(
        '${const JsonEncoder.withIndent('  ').convert(report)}\n',
      );
    }
    for (final result in results) {
      final rate = (result['stepsPerSecond']! as double) / 1e6;
      final mhz = (result['cyclesPerSecond']! as double) / 1e6;
      print(
        '${result['workload']}: ${rate.toStringAsFixed(3)} Msteps/s, '
        '${mhz.toStringAsFixed(3)} MHz; '
        '${result['cycles']} cycles; '
        'samples (us): ${result['sampleMicroseconds']}',
      );
      if (options.worker) {
        print(
          '  pause acknowledgement (us): ${result['pauseMicroseconds']}; '
          'max heartbeat gaps (us): ${result['maxHeartbeatGapMicroseconds']}',
        );
      }
      if (options.native) {
        print('  native steps per sample: ${result['nativeSteps']}');
      }
    }
  } on FormatException catch (error) {
    stderr.writeln('$error\n$_usage');
    exitCode = 64;
  } on ArgumentError catch (error) {
    stderr.writeln(error);
    exitCode = 64;
  } on FileSystemException catch (error) {
    stderr.writeln(error);
    exitCode = 1;
  } on StateError catch (error) {
    stderr.writeln(error);
    exitCode = 1;
  }
}
