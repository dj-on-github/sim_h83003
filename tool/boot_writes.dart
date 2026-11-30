// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// Who wrote a range during boot, on both images.
//
// case_state_diff says the two images already disagreed about some RAM when
// a case started. That difference was made by the boot, before any case
// began, and none of the case tools can see it: they all start their trace
// at the routine under test. This runs the boot itself and reports every
// write into a range in order, with the program counter that made it, so
// that a byte the two boots leave different can be traced to the routine
// that left it.
//
//   dart run tool/boot_writes.dart <spec.json> <FROM:LEN>
//        [--steps N] [--keep N] [--last] [--side original|rebuilt]
//
// --steps defaults to the boot length of the spec's first case. --last
// keeps only the final write to each address, which is what matters when
// the question is what the boot left behind rather than how it got there.

import 'dart:convert';
import 'dart:io';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';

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

void main(List<String> argv) {
  if (argv.length < 2) {
    print('usage: dart run tool/boot_writes.dart <spec.json> <FROM:LEN>'
        ' [--steps N] [--keep N] [--last] [--side original|rebuilt]');
    exit(2);
  }
  var keep = 60, steps = -1, last = false;
  var sides = ['original', 'rebuilt'];
  final rest = <String>[];
  for (var i = 0; i < argv.length; i++) {
    switch (argv[i]) {
      case '--steps':
        steps = int.parse(argv[++i]);
      case '--keep':
        keep = int.parse(argv[++i]);
      case '--last':
        last = true;
      case '--side':
        sides = [argv[++i]];
      default:
        rest.add(argv[i]);
    }
  }
  final spec =
      json.decode(File(rest[0]).readAsStringSync()) as Map<String, dynamic>;
  final symbols = loadSymbols(spec['symbols'] as String);
  final sorted = symbols.values.toList()..sort();
  final names = <int, String>{};
  symbols.forEach((n, a) => names[a] = n);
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
    if (best < 0) return '';
    return '  ${names[sorted[best]]}+${pc - sorted[best]}';
  }

  final p = rest[1].split(':');
  final from = hex(p[0]), len = hex(p[1]);
  if (steps < 0) {
    steps = ((spec['cases'] as List).first as Map<String, dynamic>)['boot']
            as int? ??
        0;
  }

  for (final which in sides) {
    final path =
        (which == 'original' ? spec['originalImage'] : spec['rebuiltImage'])
            as String;
    final cpu = H8Cpu();
    loadRawBinary(File(path).readAsBytesSync(), 0, cpu.mem.poke);
    cpu.reset();
    final rows = <List<int>>[];
    final lastOf = <int, List<int>>{};
    for (var i = 0; i < steps; i++) {
      final pc = cpu.pc;
      final log = <int, int>{};
      final outer = cpu.mem.undoLog;
      cpu.mem.undoLog = log;
      cpu.step();
      cpu.mem.undoLog = outer;
      if (outer != null) {
        log.forEach((addr, was) => outer.putIfAbsent(addr, () => was));
      }
      for (final addr in log.keys) {
        if (addr < from || addr >= from + len) continue;
        final row = [pc, addr, cpu.mem.peek(addr), i];
        if (last) {
          lastOf[addr] = row;
        } else if (rows.length < keep) {
          rows.add(row);
        }
      }
    }
    final out = last
        ? (lastOf.keys.toList()..sort()).map((a) => lastOf[a]!).toList()
        : rows;
    print('$which: ${out.length} write(s) into ${h6(from)}'
        '..${h6(from + len - 1)} in $steps steps');
    for (final r in out.take(keep)) {
      final where = which == 'rebuilt' ? nameOf(r[0]) : '';
      print('  step ${r[3]}  pc ${h6(r[0])}  ${h6(r[1])} = '
          "H'${h2(r[2])}$where");
    }
  }
}
