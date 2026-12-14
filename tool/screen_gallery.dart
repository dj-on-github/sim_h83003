// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// Renders every screen the dispatcher knows -- H'00 to H'4E, the seventy-nine
// entries of the table at H'2238B0 -- as a PNG, for the screen reference in
// doc/screens/.
//
// Each screen is reached the same way: the machine is booted until the
// sewing screen has laid itself out, then the screen number is put in
// H'11A169 with H'11B0A8 ("just arrived") raised, and the main loop is left
// to run. That is what screen_switch leaves behind, without its leave hook
// for the screen being left. Whatever is on the panel at the end is saved,
// along with the screen number the machine ended up on -- some screens hand
// straight on to another, and that is worth knowing too.
//
// Three screens draw a picture someone else chose, and forced cold they have
// nothing to draw. Each is primed the way the firmware primes it, with one
// example picture: the message screen with message 1 (message_show's table
// at H'11B2A2), the help page with the first help picture (the table at
// H'11B29E, as message_show_held picks it), and the full-screen tutorial
// page with the first picture pick_take hands it (the table at H'11B2AA).
//
//   dart run tool/screen_gallery.dart <image.bin> <out-dir> [settle-steps]
//                                     [--only 23,3E,...]

import 'dart:io';
import 'dart:typed_data';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/lcd.dart';

const bootSteps = 12000000;

int long(H8Cpu c, int a) =>
    (c.mem.peek(a) << 24) |
    (c.mem.peek(a + 1) << 16) |
    (c.mem.peek(a + 2) << 8) |
    c.mem.peek(a + 3);

void pokeLong(H8Cpu c, int a, int v) {
  for (var k = 0; k < 4; k++) {
    c.mem.poke(a + k, (v >> (24 - 8 * k)) & 0xFF);
  }
}

/// screen -> (where the picture pointer goes, table it comes from, offset)
const primers = {
  0x3E: (0x115D12, 0x11B2A2, 0x04),
  0x08: (0x115D12, 0x11B29E, 0x04),
  0x3A: (0x1161B8, 0x11B2AA, 0x60),
};

String hx(int v) => v.toRadixString(16).toUpperCase().padLeft(2, '0');

Uint8List frame(H8Cpu cpu, int base) {
  final grey = Uint8List(LcdFormat.width * LcdFormat.height);
  var i = 0;
  for (var y = 0; y < LcdFormat.height; y++) {
    for (var x = 0; x < LcdFormat.width; x++) {
      final byte = cpu.mem.peek(base + y * LcdFormat.stride + (x >> 2));
      final level = (byte >> (6 - 2 * (x & 3))) & 3;
      grey[i++] = LcdFormat.levels[3 - level];
    }
  }
  return grey;
}

int _crc(List<int> d) {
  var c = 0xFFFFFFFF;
  for (final b in d) {
    c ^= b;
    for (var k = 0; k < 8; k++) {
      c = (c & 1) != 0 ? (0xEDB88320 ^ (c >> 1)) : (c >> 1);
    }
  }
  return c ^ 0xFFFFFFFF;
}

List<int> _chunk(String type, List<int> data) {
  final t = type.codeUnits;
  final len = ByteData(4)..setUint32(0, data.length);
  final crc = ByteData(4)..setUint32(0, _crc([...t, ...data]));
  return [...len.buffer.asUint8List(), ...t, ...data, ...crc.buffer.asUint8List()];
}

/// 8-bit greyscale PNG, scaled up [s] times with no smoothing so the
/// panel's pixels stay square and legible, inside a [b]-pixel dark frame
/// that is not part of the panel -- most of the screens are white to the
/// edge, and without it a document cannot show where the panel ends.
List<int> png(Uint8List grey, int w, int h, int s, {int b = 3}) {
  final raw = BytesBuilder();
  final W = w * s + 2 * b, H = h * s + 2 * b;
  for (var y = 0; y < H; y++) {
    raw.addByte(0);
    final py = y - b;
    for (var x = 0; x < W; x++) {
      final px = x - b;
      final inside = py >= 0 && py < h * s && px >= 0 && px < w * s;
      raw.addByte(inside ? grey[(py ~/ s) * w + px ~/ s] : 0x40);
    }
  }
  final ihdr = ByteData(13)
    ..setUint32(0, W)
    ..setUint32(4, H)
    ..setUint8(8, 8)
    ..setUint8(9, 0);
  return [
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    ..._chunk('IHDR', ihdr.buffer.asUint8List()),
    ..._chunk('IDAT', ZLibCodec(level: 9).encode(raw.takeBytes())),
    ..._chunk('IEND', const []),
  ];
}

void main(List<String> args) {
  final image = File(args[0]).readAsBytesSync();
  final out = Directory(args[1])..createSync(recursive: true);
  final settle = args.length > 2 && !args[2].startsWith('--')
      ? int.parse(args[2])
      : 15000000;
  final oi = args.indexOf('--only');
  final only = oi >= 0
      ? args[oi + 1].split(',').map((s) => int.parse(s, radix: 16)).toList()
      : List.generate(0x4F, (i) => i);

  final report = StringBuffer('screen,ended_on,distinct_levels\n');
  for (final scr in only) {
    final cpu = H8Cpu();
    loadRawBinary(image, 0, cpu.mem.poke);
    cpu.reset();
    for (var i = 0; i < bootSteps; i++) {
      cpu.step();
    }
    final pr = primers[scr];
    if (pr != null) {
      pokeLong(cpu, pr.$1, long(cpu, long(cpu, pr.$2) + pr.$3));
    }
    cpu.mem.poke(0x11A169, scr);
    cpu.mem.poke(0x11B0A8, 0x01);
    for (var i = 0; i < settle; i++) {
      cpu.step();
    }
    final end = cpu.mem.peek(0x11A169);
    final g = frame(cpu, 0x040000);
    File('${out.path}/screen_${hx(scr)}.png').writeAsBytesSync(
        png(g, LcdFormat.width, LcdFormat.height, 2));
    final levels = g.toSet().length;
    report.writeln('${hx(scr)},${hx(end)},$levels');
    print("H'${hx(scr)} -> ended on H'${hx(end)}"
        "${end != scr ? '   (handed on)' : ''}");
  }
  File('${out.path}/gallery.csv').writeAsStringSync(report.toString());
}
