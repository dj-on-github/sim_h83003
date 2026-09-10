// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// The call sequence of one comparison case, on both images, side by side.
//
// compare_routines says *that* two runs of a routine ended up with different
// memory; when the routine is a long one that is not enough to say where they
// parted company. This runs the same case and records every subroutine call
// each side makes, then prints the point at which the two sequences stop
// agreeing -- which is nearly always the call that went wrong, or the one
// just before it.
//
//   dart run tool/trace_case.dart <spec.json> <case name>
//        [--depth N] [--hide SYMBOL] [--watch FROM:LEN] [--all]
//
// --watch takes a checksum of a range of memory before every call counted
// and once at the end, and says which call the two sides stopped agreeing
// after -- which is the one that did something different, whatever its
// arguments looked like.
//
// --depth counts calls that deep and no deeper (1, the default, is the calls
// the routine makes itself). --hide drops one routine from the list and
// lifts its own calls in its place, which is what lines the two sides up
// -- give it a symbol for the rebuilt side and a bare address for the
// original's, one --hide each
// when the original reaches a screen body through its jump table while the
// rebuild calls it as a function.
//
// Names on the rebuilt side come from the symbol file; the original's are
// bare addresses, which is what the disassembler wants anyway.

import 'dart:convert';
import 'dart:io';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/routine_compare.dart';

int hex(Object? v) =>
    v == null ? 0 : int.parse(v.toString().replaceAll("H'", ''), radix: 16);
String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";

Map<String, int> loadSymbols(String path) {
  final out = <String, int>{};
  for (final line in File(path).readAsLinesSync()) {
    final parts = line.trim().split(RegExp(r'\s+'));
    if (parts.length == 3) {
      final addr = int.tryParse(parts[0], radix: 16);
      if (addr != null) out[parts[2]] = addr;
    }
  }
  return out;
}

({int index, int width}) parseRegister(String name) {
  final m = RegExp(r'^(e?)r(\d)([lh]?)$').firstMatch(name.toLowerCase());
  if (m == null) throw FormatException('not a register: "$name"');
  return (
    index: int.parse(m.group(2)!),
    width: m.group(3)!.isNotEmpty ? 1 : (m.group(1)!.isNotEmpty ? 4 : 2)
  );
}

RoutineSide buildSide(Map<String, dynamic> spec, Map<String, int> symbols) {
  final args = <Placement>[];
  (spec['regs'] as Map<String, dynamic>? ?? const {}).forEach((n, v) {
    args.add(RegisterArg(parseRegister(n).index, hex(v)));
  });
  (spec['stack'] as Map<String, dynamic>? ?? const {}).forEach((off, s) {
    final p = s.toString().split(':');
    args.add(StackArg(hex(off), int.parse(p[0]), hex(p[1])));
  });
  final address = spec.containsKey('symbol')
      ? (symbols[spec['symbol']] ??
          (throw FormatException('no symbol "${spec['symbol']}"')))
      : hex(spec['addr']);
  return RoutineSide(address: address, args: args);
}

/// Whether the instruction at [pc] is a call, so that the next PC is the
/// routine being entered. JSR is H'5E (absolute), H'5D (register indirect)
/// and H'5F (through the vector table); BSR is H'55 (byte) and H'5C (word).
bool isCall(H8Cpu cpu, int pc) {
  final b = cpu.mem.peek(pc);
  return b == 0x55 || b == 0x5C || b == 0x5D || b == 0x5E || b == 0x5F;
}


H8Cpu boot(String path, int steps) {
  final cpu = H8Cpu();
  loadRawBinary(File(path).readAsBytesSync(), 0, cpu.mem.poke);
  cpu.reset();
  for (var i = 0; i < steps; i++) {
    cpu.step();
  }
  // The same masking compare_routines does: interrupts off, the five timer
  // enables cleared and the counters stopped, so that the two sides run the
  // same window rather than one of them taking a millisecond handler the
  // other does not.
  cpu.ccr |= 0x80;
  for (final tier in [0xFFFF66, 0xFFFF70, 0xFFFF7A, 0xFFFF84, 0xFFFF94]) {
    cpu.writeB(tier, 0x00);
  }
  cpu.writeB(0xFFFF60, 0x00);
  return cpu;
}


/// Every write a run makes, in order, as (pc, addr, value) -- skipping the
/// routine's own frame and the code region, which differ between the two
/// images by construction.
List<List<int>> writes(H8Cpu cpu, RoutineSide side, List<Seed> seed,
    int limit, int sp) {
  for (final s in seed) {
    cpu.writeB(s.address, s.value);
  }
  for (var i = 0; i < 4; i++) {
    cpu.mem.poke(sp + i, (0x00FFF800 >> (8 * (3 - i))) & 0xFF);
  }
  for (final a in side.args) {
    switch (a) {
      case RegisterArg(:final index, :final value):
        cpu.er[index] = value;
      case StackArg(:final offset, :final size, :final value):
        for (var i = 0; i < size; i++) {
          cpu.mem.poke(sp + offset + i, (value >> (8 * (size - 1 - i))) & 0xFF);
        }
    }
  }
  cpu.er[7] = sp;
  cpu.pc = side.address;

  final out = <List<int>>[];
  final log = <int, int>{};
  cpu.mem.undoLog = log;
  var steps = 0;
  while (cpu.pc != 0x00FFF800 && steps < limit) {
    final pc = cpu.pc;
    log.clear();
    cpu.step();
    steps++;
    log.forEach((addr, _) {
      if (addr >= 0x200000 && addr < 0x251000) return;
      if (addr < sp + 0x20 && addr >= sp - 0x2000) return;
      out.add([pc, addr, cpu.mem.peek(addr)]);
    });
  }
  cpu.mem.undoLog = null;
  return out;
}

void main(List<String> argv) {
  final spec =
      json.decode(File(argv[0]).readAsStringSync()) as Map<String, dynamic>;
  final symbols = loadSymbols(spec['symbols'] as String);
  final c = (spec['cases'] as List)
      .cast<Map<String, dynamic>>()
      .firstWhere((x) => x['name'] == argv[1]);
  final seed = <Seed>[];
  (c['seed'] as Map<String, dynamic>? ?? const {})
      .forEach((k, v) => seed.add(Seed(hex(k), hex(v))));
  final bootSteps = c['boot'] as int? ?? 0;

  final out = <List<List<int>>>[];
  for (final path in [spec['originalImage'], spec['rebuiltImage']]) {
    final cpu = boot(path as String, bootSteps);
    final side = buildSide(
        c[path == spec['originalImage'] ? 'original' : 'rebuilt']
            as Map<String, dynamic>,
        symbols);
    out.add(writes(cpu, side, seed, 40000000, 0x00FFF600));
  }
  final a = out[0], b = out[1];
  print('original made ${a.length} writes, rebuild ${b.length}');
  final n = a.length < b.length ? a.length : b.length;
  var shown = 0;
  for (var i = 0; i < n; i++) {
    if (a[i][1] != b[i][1] || a[i][2] != b[i][2]) {
      print('write $i differs:');
      for (var k = (i - 4 < 0 ? 0 : i - 4); k < i + 12 && k < n; k++) {
        print('  ${k == i ? ">" : " "} $k  '
            'orig pc=${h6(a[k][0])} ${h6(a[k][1])}='
            '${a[k][2].toRadixString(16).padLeft(2, '0')}    '
            'rebuild pc=${h6(b[k][0])} ${h6(b[k][1])}='
            '${b[k][2].toRadixString(16).padLeft(2, '0')}');
      }
      shown++;
      break;
    }
  }
  if (shown == 0) print('every write agrees for the first $n');
}
