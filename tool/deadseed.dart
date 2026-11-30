// Which addresses a case names in "seed" or "fill" the bus throws away.
//
// A case puts a machine into the state it wants by writing bytes.  Most
// addresses are plain RAM and a write sticks.  Some are device registers,
// and a device decides for itself what a write means: the serial receive
// register is read-only, so a case that names H'FFFFB5 to say "this byte
// arrived" sets nothing at all, and the routine reads whatever the boot
// left there.  The case still PASSES -- both sides read the same wrong
// byte -- so nothing in tools/check.sh can see it.  111 cases in this tree
// were in that state, every one of them naming H'FFFFB5, and between them
// they tested one value of the arriving byte instead of twelve.
//
//     dart run tool/deadseed.dart <spec.json> [--steps N]
//
// It boots a machine the way a case does, then for every address any case
// names it writes all-noughts and then all-ones through the CPU's own write
// and reads back.  Where the two reads agree the write changed nothing and
// the address is reported; where they differ in some bits only, the address
// is reported with the bits that did move, because a case naming one of the
// others is still setting nothing.  A device register with reserved bits --
// most of the timer's -- lands in the second group and is not a fault.
//
// What to do about a report depends on the register:
//   * a receive register (H'FFFFB5, H'FFFFBD) -- use "serial": {"0": "VV"}
//   * a serial status register (H'FFFFB4, H'FFFFBC) -- "ssr": {"0": "VV"};
//     a write can only CLEAR those flags, so a fill can never raise one
//   * an A/D result register (H'FFFFE0..H'FFFFE7) -- "reading": {"N": "VV"}
//
// Two kinds of false report:
//   * a port's data register under an input direction reads the pin, not
//     what was written.  The write did stick; a routine that sets the
//     direction first will see it.  The port addresses are H'FFFFC0 up.
//   * an address the boot has left a device watching, where the device
//     answers from its own state.  The same caveat: the write stuck.
// Everything else is a case setting nothing.
import 'dart:io';
import 'dart:convert';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';

String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";
int hex(dynamic v) => v is int ? v : int.parse(v as String, radix: 16);

void main(List<String> argv) {
  if (argv.isEmpty) {
    print('usage: dart run tool/deadseed.dart <spec.json> [--steps N]');
    exit(2);
  }
  var steps = 1900000;
  final i = argv.indexOf('--steps');
  if (i >= 0) steps = int.parse(argv[i + 1]);

  final spec = jsonDecode(File(argv[0]).readAsStringSync())
      as Map<String, dynamic>;
  final cases = (spec['cases'] as List).cast<Map<String, dynamic>>();
  final fills = spec['fills'] as Map<String, dynamic>? ?? const {};

  // Every address any case names, and one case name for each so a report
  // can be chased back to the case that made it.
  final named = <int, String>{};
  void note(Map<String, dynamic> m, String who) {
    m.forEach((key, _) {
      final p = key.split(':');
      final from = hex(p[0]);
      final span = p.length > 1 ? hex(p[1]) : 1;
      for (var k = 0; k < span; k++) {
        named.putIfAbsent(from + k, () => who);
      }
    });
  }
  for (final c in cases) {
    final who = c['name'] as String? ?? '?';
    note(c['seed'] as Map<String, dynamic>? ?? const {}, who);
    note(c['fill'] as Map<String, dynamic>? ?? const {}, who);
    final base = c['fillBase'];
    if (base != null) {
      note(fills[base] as Map<String, dynamic>? ?? const {}, who);
    }
  }

  final image = spec['originalImage'] as String;
  final cpu = H8Cpu();
  loadRawBinary(File(image).readAsBytesSync(), 0, cpu.mem.poke);
  cpu.reset();
  for (var k = 0; k < steps; k++) {
    cpu.step();
  }

  String h2(int v) =>
      "H'${v.toRadixString(16).toUpperCase().padLeft(2, '0')}";

  var dead = 0, partial = 0;
  for (final at in named.keys.toList()..sort()) {
    final was = cpu.readB(at);
    cpu.writeB(at, 0x00);
    final lo = cpu.readB(at);
    cpu.writeB(at, 0xFF);
    final hi = cpu.readB(at);
    cpu.writeB(at, was);
    final moved = lo ^ hi;
    if (moved == 0xFF) continue;
    if (moved == 0x00) {
      dead++;
      print('${h6(at)}  NOTHING a case writes here sticks; boot left '
          '${h2(was)}   e.g. ${named[at]}');
    } else {
      partial++;
      print('${h6(at)}  only ${h2(moved)} of a write sticks; boot left '
          '${h2(was)}   e.g. ${named[at]}');
    }
  }
  print('$dead addresses take nothing a case writes, $partial take part of '
      'it, of ${named.length} named');
}
