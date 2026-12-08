import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';

import '../tool/cpu_benchmark.dart';

void main() {
  test(
    'worker benchmark retains direct results and reports responsiveness',
    () async {
      final result = await measureBenchmark(
        'ram',
        BenchmarkOptions([
          '--worker',
          '--steps',
          '4096',
          '--samples',
          '1',
          '--warmup',
          '0',
        ]),
        null,
      );
      final cpu = createBenchmarkCpu('ram');
      runBenchmarkSteps(cpu, 4096);
      expect(result['final'], benchmarkState(cpu));
      expect(result['pauseMicroseconds'], greaterThan(0));
      expect(result['workerCyclesPerSecond'], hasLength(1));
      expect(result['maxHeartbeatGapMicroseconds'], hasLength(1));
    },
  );

  test('rejects invalid budgets and missing firmware', () {
    for (final args in [
      ['--steps', '0'],
      ['--samples', '-1'],
      ['--warmup', '-1'],
      ['--steps'],
      ['--workload', 'missing'],
      ['--workload', 'firmware'],
      ['--workload', 'sewing'],
      ['--unknown'],
    ]) {
      expect(() => BenchmarkOptions(args), throwsFormatException);
    }
  });

  test('synthetic workloads do useful, repeatable work', () {
    for (final workload in benchmarkWorkloads.take(4)) {
      final a = createBenchmarkCpu(workload);
      final b = createBenchmarkCpu(workload);
      final cycles = runBenchmarkSteps(a, 1024);
      expect(cycles, greaterThan(0));
      expect(runBenchmarkSteps(b, 1024), cycles);
      expect(benchmarkState(a), benchmarkState(b));
      expect(a.sleeping, isFalse);
      expect(a.pc, inInclusiveRange(0x1000, 0x100A));
      switch (workload) {
        case 'alu':
          expect(a.er[0], isNot(0));
        case 'ram':
          expect(a.mem.peek(0x40000), 0xFF);
          expect(a.er[1], 0xFF00);
        case 'peripherals':
          expect(a.itu.channels.first.tcnt, greaterThan(0));
          expect(a.er[2] & 0xFF, a.sci0.ssr);
        case 'dma':
          expect(a.dmac.transferCount, greaterThan(0));
          expect(a.mem.peek(0xFFFF10), 0xA5);
      }
    }
  });

  test('firmware starts from reset, and illegal instructions fail', () {
    final image = Uint8List(0x104);
    image[2] = 1; // Reset PC = 0x100.
    image.setAll(0x100, [0x00, 0x00, 0x40, 0xFC]); // NOP; BRA 0x100.
    final cpu = createBenchmarkCpu('firmware', image: image);
    expect(cpu.pc, 0x100);
    expect(runBenchmarkSteps(cpu, 4), 12);
    expect(cpu.pc, 0x100);
    cpu.mem.poke(0x100, 0xFF);
    cpu.mem.poke(0x101, 0xFF); // MOV.B #0xFF,R7L is legal.
    cpu.mem.poke(0x102, 0x00);
    cpu.mem.poke(0x103, 0x01); // Invalid NOP encoding.
    expect(() => runBenchmarkSteps(cpu, 2), throwsStateError);
  });

  test('sleep ticks are timed as steps rather than retired instructions', () {
    final image = Uint8List(0x102)..[2] = 1;
    image.setAll(0x100, [0x01, 0x80]);
    final cpu = createBenchmarkCpu('firmware', image: image);
    expect(runBenchmarkSteps(cpu, 4), 8);
    expect(cpu.sleeping, isTrue);
  });

  test(
    'JSON results retain samples, median, work count and final state',
    () async {
      final result = await measureBenchmark(
        'ram',
        BenchmarkOptions([
          '--steps',
          '1024',
          '--samples',
          '2',
          '--warmup',
          '0',
        ]),
        null,
      );
      expect(result['steps'], 1024);
      expect(result['sampleMicroseconds'], hasLength(2));
      expect(result['cycles'], greaterThan(0));
      expect(result['stepsPerSecond'], greaterThan(0));
      final cpu = createBenchmarkCpu('ram');
      runBenchmarkSteps(cpu, 1024);
      expect(result['final'], benchmarkState(cpu));
    },
  );
}
