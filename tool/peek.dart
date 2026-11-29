import 'dart:io';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6,'0')}";
void main(List<String> a) {
  final steps = int.parse(a[1]);
  final cpu = H8Cpu();
  loadRawBinary(File(a[0]).readAsBytesSync(), 0, cpu.mem.poke);
  cpu.reset();
  for (var i = 0; i < steps; i++) { cpu.step(); }
  for (final spec in a.skip(2)) {
    final p = spec.split(':');
    final at = int.parse(p[0], radix: 16);
    final n = p.length > 1 ? int.parse(p[1], radix: 16) : 4;
    final b = <String>[];
    for (var k = 0; k < n; k++) {
      b.add(cpu.mem.peek(at + k).toRadixString(16).toUpperCase().padLeft(2,'0'));
    }
    print('${h6(at)}: ${b.join(' ')}');
  }
}
