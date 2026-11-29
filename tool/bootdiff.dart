// ignore_for_file: avoid_print
// Boot two images and report where their RAM disagrees.
//
// A routine that reads an initialised variable fails every case that touches
// it, so a wrong boot shows up as hundreds of unrelated failures. This says
// how much of RAM still disagrees and which runs of it, which is the only
// cheap way to tell an upstream fault from a routine that is really wrong.
//
//   dart run tool/bootdiff.dart <a.bin> <b.bin> <stepsA> <stepsB> [RANGE...]
//   RANGE is START:END in hex; the default covers the board's RAM.
import 'dart:io';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';

String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";

H8Cpu boot(String path, int steps) {
  final cpu = H8Cpu();
  loadRawBinary(File(path).readAsBytesSync(), 0, cpu.mem.poke);
  cpu.reset();
  for (var i = 0; i < steps; i++) {
    cpu.step();
  }
  return cpu;
}

void main(List<String> a) {
  final x = boot(a[0], int.parse(a[2]));
  final y = boot(a[1], int.parse(a[3]));
  final ranges = a.length > 4
      ? a.skip(4).map((r) {
          final p = r.split(':');
          return [int.parse(p[0], radix: 16), int.parse(p[1], radix: 16)];
        }).toList()
      : [
          [0x0E0000, 0x100000],
          [0x100000, 0x120000],
        ];
  for (final r in ranges) {
    var diff = 0, runs = 0;
    int? start;
    final out = <String>[];
    for (var at = r[0]; at < r[1]; at++) {
      final same = x.mem.peek(at) == y.mem.peek(at);
      if (!same) {
        diff++;
        start ??= at;
      } else if (start != null) {
        runs++;
        if (out.length < 40) {
          out.add('  ${h6(start)}-${h6(at - 1)}  ${at - start} bytes');
        }
        start = null;
      }
    }
    if (start != null) {
      runs++;
      out.add('  ${h6(start)}-${h6(r[1] - 1)}  ${r[1] - start} bytes');
    }
    print('${h6(r[0])}-${h6(r[1] - 1)}: $diff bytes differ in $runs runs');
    for (final l in out) {
      print(l);
    }
    if (runs > 40) print('  ... ${runs - 40} more runs');
  }
}
