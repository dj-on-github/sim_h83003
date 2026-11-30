// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// The call stack standing over each write into a range, on both images.
//
// trace_writes says which instruction wrote somewhere; when that instruction
// is inside a leaf primitive -- plot_pixel, mem_fill -- the program counter
// says nothing, because every drawing routine in the application goes
// through it. This keeps the frame stack as the case runs and prints, for
// each write, the chain of routines that were entered to reach it, together
// with the registers each was entered with. That is what names the caller
// that passed the wrong colour.
//
//   dart run tool/trace_stack.dart <spec.json> <case name> <FROM:LEN>
//        [--keep N] [--side original|rebuilt] [--value HH] [--depth N]
//
// --keep is how many writes to report (10 by default; a vertical line is
// hundreds of identical ones). --value reports only writes that put that
// byte there, which is the usual way in: compare_routines has already said
// what the wrong byte is. --depth trims the printed chain to its innermost
// N frames.
//
// Frames are followed by the stack pointer, the same way trace_case does it,
// because several routines here leave through a jump rather than an RTS.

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
  if (argv.length < 3) {
    print('usage: dart run tool/trace_stack.dart <spec.json> <case name>'
        ' <FROM:LEN> [--keep N] [--side original|rebuilt] [--value HH]'
        ' [--depth N]');
    exit(2);
  }
  var keep = 10, want = -1, depth = 6;
  var sides = ['original', 'rebuilt'];
  final rest = <String>[];
  for (var i = 0; i < argv.length; i++) {
    switch (argv[i]) {
      case '--keep':
        keep = int.parse(argv[++i]);
      case '--value':
        want = hex(argv[++i]);
      case '--depth':
        depth = int.parse(argv[++i]);
      case '--side':
        sides = [argv[++i]];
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
  String nameOf(int pc) {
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
    if (best < 0) return h6(pc);
    final base = sorted[best];
    return pc == base
        ? names[base]!
        : '${names[base]}+${pc - base}';
  }

  final c = (spec['cases'] as List)
      .cast<Map<String, dynamic>>()
      .firstWhere((x) => x['name'] == rest[1],
          orElse: () => throw FormatException('no case "${rest[1]}"'));
  final p = rest[2].split(':');
  final from = hex(p[0]), len = hex(p[1]);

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

    print('$which:');
    final frames = <({int sp, int pc, String args})>[];
    var shown = 0, steps = 0;
    const limit = 40000000;
    while (cpu.pc != sentinel && steps < limit && shown < keep) {
      while (frames.isNotEmpty && cpu.er[7] > frames.last.sp) {
        frames.removeLast();
      }
      final was = cpu.pc;
      final call = isCall(cpu, was);
      final log = <int, int>{};
      final outer = cpu.mem.undoLog;
      cpu.mem.undoLog = log;
      cpu.step();
      cpu.mem.undoLog = outer;
      if (outer != null) {
        log.forEach((addr, was) => outer.putIfAbsent(addr, () => was));
      }
      steps++;
      if (call) {
        int w(int a) => (cpu.mem.peek(a) << 8) | cpu.mem.peek(a + 1);
        final sp = cpu.er[7];
        String hx(int v) => v.toRadixString(16).toUpperCase();
        final args = 'er0=${hx(cpu.er[0] & 0xFFFFFF)} '
            'er1=${hx(cpu.er[1] & 0xFFFFFF)} '
            'er2=${hx(cpu.er[2] & 0xFFFFFF)} '
            'er3=${hx(cpu.er[3] & 0xFFFFFF)} '
            'er4=${hx(cpu.er[4] & 0xFFFFFF)} '
            'er5=${hx(cpu.er[5] & 0xFFFFFF)} '
            'er6=${hx(cpu.er[6] & 0xFFFFFF)} '
            'sp+4=${[
              for (var k = 4; k <= 22; k += 2) hx(w(sp + k))
            ].join(',')}';
        frames.add((sp: sp, pc: cpu.pc, args: args));
        continue;
      }
      for (final addr in log.keys) {
        if (addr < from || addr >= from + len) continue;
        final now = cpu.mem.peek(addr);
        if (want >= 0 && now != want) continue;
        if (shown >= keep) break;
        shown++;
        print('  ${h6(addr)} = H\'${h2(now)}   pc ${h6(was)}');
        final chain = frames.length <= depth
            ? frames
            : frames.sublist(frames.length - depth);
        for (final f in chain) {
          // Only the rebuilt side has a symbol file; naming the original's
          // frames from it would print the rebuild's layout over the ROM's
          // addresses, which is worse than no name at all.
          final label = which == 'rebuilt' ? nameOf(f.pc) : h6(f.pc);
          print('      ${label.padRight(28)} ${f.args}');
        }
      }
    }
    if (shown == 0) print('  no write in range');
  }
}
