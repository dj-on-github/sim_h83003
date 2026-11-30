// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// Where a case's run is spending its steps, and the stack it is doing it in.
//
// "the rebuild did not return" says nothing at all: no byte is wrong, only
// the budget is gone. This runs one side of a case for a step budget,
// counts the steps against the routine each one was in, and prints the
// busiest routines and the stack as it stood when the budget ran out. A
// routine with most of the steps and a stack that does not move is the
// loop.
//
//   dart run tool/hang_profile.dart <spec.json> <case name>
//        [--steps N] [--side original|rebuilt] [--top N] [--raw]
//
// --raw counts each program counter on its own instead of bucketing by
// routine, which is what says which instruction a two-instruction loop is
// sitting on.
//
// Names come from the symbol file, so they are right for the rebuilt side
// and absent for the original's, which prints bare addresses instead.

import 'dart:convert';
import 'dart:io';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/routine_compare.dart';

int hex(Object? v) =>
    v == null ? 0 : int.parse(v.toString().replaceAll("H'", ''), radix: 16);
String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";
String h2(int v) => v.toRadixString(16).toUpperCase().padLeft(2, '0');

Map<String, int> loadSymbols(String path) {
  final out = <String, int>{};
  for (final line in File(path).readAsLinesSync()) {
    final parts = line.trim().split(RegExp(r'\s+'));
    // Only the text symbols. The debug sections put .LLST2 and
    // .Ldebug_abbrev0 at dozens of addresses with type N, and a nearest-
    // symbol lookup that counts them names every routine after one of them.
    if (parts.length == 3 && (parts[1] == 'T' || parts[1] == 't')) {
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
  cpu.ccr |= 0x80;
  for (final tier in [0xFFFF66, 0xFFFF70, 0xFFFF7A, 0xFFFF84, 0xFFFF94]) {
    cpu.writeB(tier, 0x00);
  }
  cpu.writeB(0xFFFF60, 0x00);
  return cpu;
}

void seedFill(H8Cpu cpu, Map<String, dynamic> fill) {
  fill.forEach((key, value) {
    final p = key.split(':');
    final from = hex(p[0]);
    final span = p.length > 1 ? hex(p[1]) : 1;
    for (var i = 0; i < span; i++) {
      cpu.writeB(from + i, hex(value));
    }
  });
}


void main(List<String> argv) {
  if (argv.length < 2) {
    print('usage: dart run tool/hang_profile.dart <spec.json> <case name>'
        ' [--steps N] [--side original|rebuilt] [--top N]');
    exit(2);
  }
  var steps = 2000000, top = 15;
  var raw = false;
  var sides = ['rebuilt'];
  final rest = <String>[];
  for (var i = 0; i < argv.length; i++) {
    switch (argv[i]) {
      case '--steps':
        steps = int.parse(argv[++i]);
      case '--top':
        top = int.parse(argv[++i]);
      case '--raw':
        raw = true;
      case '--side':
        // One ++i, not two. `argv[++i] == 'both' ? ... : [argv[++i - 1]]`
        // stepped the index again on the else arm and swallowed the NEXT
        // argument, so `--side rebuilt --steps N` silently dropped the
        // budget and the tool kept reporting its 2,000,000-step default.
        final side = argv[++i];
        sides = side == 'both' ? ['original', 'rebuilt'] : [side];
      default:
        rest.add(argv[i]);
    }
  }
  final spec =
      json.decode(File(rest[0]).readAsStringSync()) as Map<String, dynamic>;
  final symbols = loadSymbols(spec['symbols'] as String);
  final names = <int, String>{};
  symbols.forEach((n, a) => names[a] = n);
  final sorted = names.keys.toList()..sort();
  int baseOf(int pc) {
    var lo = 0, hi = sorted.length - 1, best = -1;
    while (lo <= hi) {
      final mid = (lo + hi) >> 1;
      if (sorted[mid] <= pc) {
        best = mid;
        lo = mid + 1;
      } else {
        hi = mid - 1;
      }
    }
    // No symbol below this pc at all: bucket by page, so a run that has
    // left the application shows as an address rather than as symbol nought.
    return best < 0 ? (pc & ~0xFF) : sorted[best];
  }

  final c = (spec['cases'] as List)
      .cast<Map<String, dynamic>>()
      .firstWhere((x) => x['name'] == rest[1],
          orElse: () => throw FormatException('no case "${rest[1]}"'));
  final bootSteps = c['boot'] as int? ?? 0;
  final seed = <Seed>[];
  (c['seed'] as Map<String, dynamic>? ?? const {})
      .forEach((k, v) => seed.add(Seed(hex(k), hex(v))));

  for (final which in sides) {
    final path =
        (which == 'original' ? spec['originalImage'] : spec['rebuiltImage'])
            as String;
    final cpu = boot(path, bootSteps);
    seedFill(
        cpu, composeFill(c, spec['fills'] as Map<String, dynamic>? ?? const {}));
    // The peripheral inputs, which no fill can set: see CaseInputs. Without
    // these a trace takes a different path from the comparison it is meant
    // to explain.
    CaseInputs.of(c).applyTo(cpu);
    final side = buildSide(c[which] as Map<String, dynamic>, symbols);
    for (final s in seed) {
      cpu.writeB(s.address, s.value);
    }
    const sentinel = 0x00FFF800;
    const sp0 = 0x00FFF600;
    for (var i = 0; i < 4; i++) {
      cpu.mem.poke(sp0 + i, (sentinel >> (8 * (3 - i))) & 0xFF);
    }
    for (final a in side.args) {
      switch (a) {
        case RegisterArg(:final index, :final value):
          cpu.er[index] = value;
        case StackArg(:final offset, :final size, :final value):
          for (var i = 0; i < size; i++) {
            cpu.mem
                .poke(sp0 + offset + i, (value >> (8 * (size - 1 - i))) & 0xFF);
          }
      }
    }
    cpu.er[7] = sp0;
    cpu.pc = side.address;

    final tally = <int, int>{};
    final frames = <({int sp, int pc})>[];
    var n = 0;
    var returned = false;
    while (n < steps) {
      if (cpu.pc == sentinel) {
        returned = true;
        break;
      }
      while (frames.isNotEmpty && cpu.er[7] > frames.last.sp) {
        frames.removeLast();
      }
      final was = cpu.pc;
      final call = isCall(cpu, was);
      final base = raw
          ? was
          : (which == 'rebuilt' ? baseOf(was) : (was & ~0xFF));
      tally[base] = (tally[base] ?? 0) + 1;
      cpu.step();
      n++;
      if (call) frames.add((sp: cpu.er[7], pc: cpu.pc));
    }
    print('$which: ${returned ? "returned after" : "still running at"}'
        ' $n steps');
    final rows = tally.entries.toList()
      ..sort((a, b) => b.value.compareTo(a.value));
    for (final r in rows.take(top)) {
      final label = raw
          ? h6(r.key)
          : (which == 'rebuilt'
              ? (names[r.key] ?? h6(r.key))
              : '${h6(r.key)}..');
      print('  ${(r.value * 100 / n).toStringAsFixed(1).padLeft(5)}%'
          '  ${r.value.toString().padLeft(9)}  $label');
    }
    print('  stack when the budget ran out:');
    for (final f in frames) {
      final label =
          which == 'rebuilt' ? (names[baseOf(f.pc)] ?? h6(f.pc)) : h6(f.pc);
      print('      $label');
    }
  }
}
