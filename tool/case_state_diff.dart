// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// What a case's two images already disagree about before the routine runs.
//
// compare_routines reports the bytes each side *changed*, which hides a
// difference the two images were carrying at the moment the case started.
// When a routine reads a table out of RAM that boot fills -- a thumbnail
// pointer, a strip list, a decoded bitmap in scratch -- the two boots can
// leave different bytes there, and then both sides run correctly and still
// end up drawing different pixels. That is not a fault in the C, and there
// is no way to tell it from one without looking.
//
//   dart run tool/case_state_diff.dart <spec.json> <case name> <FROM:LEN>
//        [--limit N]
//
// Prints the addresses in the range whose contents differ after the boot
// and the case's own seed and fill have been applied, and nothing else has
// run. An empty report means the two sides genuinely started level.

import 'dart:convert';
import 'dart:io';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/routine_compare.dart';

int hex(Object? v) =>
    v == null ? 0 : int.parse(v.toString().replaceAll("H'", ''), radix: 16);
String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";
String h2(int v) => v.toRadixString(16).toUpperCase().padLeft(2, '0');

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
    print('usage: dart run tool/case_state_diff.dart <spec.json>'
        ' <case name> <FROM:LEN> [--limit N]');
    exit(2);
  }
  var limit = 40;
  final rest = <String>[];
  for (var i = 0; i < argv.length; i++) {
    if (argv[i] == '--limit') {
      limit = int.parse(argv[++i]);
    } else {
      rest.add(argv[i]);
    }
  }
  final spec =
      json.decode(File(rest[0]).readAsStringSync()) as Map<String, dynamic>;
  final c = (spec['cases'] as List)
      .cast<Map<String, dynamic>>()
      .firstWhere((x) => x['name'] == rest[1],
          orElse: () => throw FormatException('no case "${rest[1]}"'));
  final p = rest[2].split(':');
  final from = hex(p[0]), len = hex(p[1]);

  final bootSteps = c['boot'] as int? ?? 0;
  final cpus = <String, H8Cpu>{};
  for (final which in ['original', 'rebuilt']) {
    final path =
        (which == 'original' ? spec['originalImage'] : spec['rebuiltImage'])
            as String;
    final cpu = boot(path, bootSteps);
    seedFill(cpu,
        composeFill(c, spec['fills'] as Map<String, dynamic>? ?? const {}));
    (c['seed'] as Map<String, dynamic>? ?? const {})
        .forEach((k, v) => cpu.writeB(hex(k), hex(v)));
    // The peripheral inputs, which no fill can set: see CaseInputs. Without
    // these a trace takes a different path from the comparison it is meant
    // to explain.
    CaseInputs.of(c).applyTo(cpu);
    cpus[which] = cpu;
  }

  var n = 0;
  for (var a = from; a < from + len; a++) {
    final o = cpus['original']!.mem.peek(a);
    final r = cpus['rebuilt']!.mem.peek(a);
    if (o == r) continue;
    n++;
    if (n <= limit) {
      print('  ${h6(a)}: original H\'${h2(o)}, rebuild H\'${h2(r)}');
    }
  }
  if (n == 0) {
    print('  the two sides start level over ${h6(from)}..${h6(from + len - 1)}');
  } else {
    print('  $n of $len bytes differ before the routine runs');
  }
}
