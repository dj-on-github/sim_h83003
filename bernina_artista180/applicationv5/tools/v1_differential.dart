// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
//
// The V1 path against the machine V1 modules actually shipped with.
//
// tools/v1mode.sh asks whether the V1 switch takes effect. This asks the
// harder question: whether what it switches to is RIGHT. It runs the real
// V1.47 application ROM's own link interrupts and applicationv5's side by
// side on the same inputs, and compares the bytes that reach the wire.
//
// That comparison is possible because the two builds keep their link state
// in the same order, H'3DE apart: H'11EEC0 in V1.47 is H'11F29E here, and
// every field of the transmit and receive blocks follows. The data the
// messages are read FROM did move, and not by a constant, so each of those
// is mapped by name below -- the slot record, the slot index, the module's
// geometry bytes. Those mappings are the evidence of MODULE_V1_SUPPORT.md
// section 3, so this is a test of the logic given the mapping, not of the
// mapping itself.
//
//   dart run bernina_artista180/applicationv5/tools/v1_differential.dart
//
// Run from the repository root. The V1.47 image is the original ROM, not
// applicationv1's reconstruction: --also-v1 adds the reconstruction as a
// third side, which is worth doing when applicationv1 itself has changed.
//
// Exit status is zero only if every row agrees.

import 'dart:io';
import 'dart:typed_data';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';

const int sentinel = 0x00FFF800;
const int scratchSp = 0x00FFF600;
const int stepLimit = 20000000;

/// Where the payload block is parked, at the same absolute address on both
/// sides: both builds read it through a base pointer the case supplies, so
/// nothing has to be mapped and the bytes out are directly comparable.
const int blockBase = 0x00130000;

/// The link state block, by the name this file uses and the V1.47 address.
/// Every one of these is at the same offset in applicationv5, H'3DE higher.
const Map<String, (int, int)> linkField = {
  // the transmit side
  'state': (0x11EEC0, 1), // 0 idle, 1 sending, 2 sending the checksum
  'blk': (0x11EEC1, 1), // which H'200-byte block of a bulk message
  'msg': (0x11EEC3, 1), // the message being sent
  'sub': (0x11EEC4, 1), // its sub-code
  'out': (0x11EEC5, 1), // THE WIRE BYTE: what this interrupt decided to send
  'sum': (0x11EEC6, 1), // the running checksum
  'idx': (0x11EEC8, 2), // which byte of the message
  'len': (0x11EECA, 2), // how many bytes the message announced
  'src': (0x11EECC, 4), // the address the payload byte was read from
  'base': (0x11EED0, 4), // the bulk block's base pointer
  'plane': (0x11EED6, 1), // which plane of a bulk block
  // the receive side
  'rstate': (0x11EED8, 1),
  'rmsg': (0x11EEDB, 1),
  'rsub': (0x11EEDC, 1),
  'rbyte': (0x11EEDD, 1),
  'ridx': (0x11EEE0, 2),
  'rlen': (0x11EEE2, 2),
  'rdst': (0x11EEE4, 4),
  'rblk': (0x11EED9, 1), // which H'200-byte block is arriving
  'rbase': (0x11EEE8, 4), // the receive side's own base pointer
  'rplane': (0x11EEED, 1),
};

/// One of the machines being compared.
class Side {
  Side(this.name, String imagePath, this.txi, this.rxi, this.shift, this.data)
      : image = File(imagePath).readAsBytesSync();

  final String name;
  final Uint8List image;

  /// The transmit and receive interrupt bodies, as a callable address.
  final int txi, rxi;

  /// What to add to a [linkField] address to reach this build's copy.
  final int shift;

  /// Everything that is NOT a constant shift: the tables the messages are
  /// read from, which moved when the application grew.
  final Map<String, int> data;
}

class Machine {
  Machine(this.side) {
    cpu = H8Cpu();
    loadRawBinary(side.image, 0, cpu.mem.poke);
    cpu.reset();
  }

  final Side side;
  late final H8Cpu cpu;

  int addrOf(String name) {
    final l = linkField[name];
    if (l != null) return l.$1 + side.shift;
    final d = side.data[name];
    if (d != null) return d;
    throw ArgumentError('${side.name} has no address for "$name"');
  }

  int widthOf(String name) => linkField[name]?.$2 ?? 1;

  void pokeAt(int a, int w, int v) {
    for (var i = 0; i < w; i++) {
      cpu.mem.poke(a + i, (v >> (8 * (w - 1 - i))) & 0xFF);
    }
  }

  int peekAt(int a, int w) {
    var v = 0;
    for (var i = 0; i < w; i++) {
      v = (v << 8) | cpu.mem.peek(a + i);
    }
    return v;
  }

  void set(String name, int v) => pokeAt(addrOf(name), widthOf(name), v);
  int get(String name) => peekAt(addrOf(name), widthOf(name));

  /// Calls one of the two interrupt bodies. [rx] is the byte the receiver
  /// finds in RDR0, which is a modelled register and cannot be poked.
  bool call(int pc, {int? rx}) {
    if (rx != null) cpu.sci0.rdr = rx;
    pokeAt(scratchSp, 4, sentinel);
    cpu.er[7] = scratchSp;
    cpu.pc = pc;
    var steps = 0;
    while (cpu.pc != sentinel && steps < stepLimit) {
      cpu.step();
      steps++;
    }
    return cpu.pc == sentinel;
  }
}

String h(int v, int w) =>
    v.toRadixString(16).toUpperCase().padLeft(w * 2, '0');

int pass = 0, fail = 0;
final List<String> failures = [];

/// Compares one readout across the sides. [fields] names what to read and
/// is printed in that order, so a row reads as the frame step it is.
void row(String what, List<Machine> ms, List<String> fields) {
  final shown = <String>[];
  var same = true;
  for (final f in fields) {
    final vs = [for (final m in ms) m.get(f)];
    final w = linkField[f]?.$2 ?? 1;
    if (vs.any((v) => v != vs[0])) {
      same = false;
      shown.add('$f=${[for (final v in vs) h(v, w)].join("/")}  <-- differs');
    } else {
      shown.add('$f=${h(vs[0], w)}');
    }
  }
  if (same) {
    pass++;
    print('  ok    ${what.padRight(52)} ${shown.join("  ")}');
  } else {
    fail++;
    final line = '  FAIL  ${what.padRight(52)} ${shown.join("  ")}';
    failures.add('$what: ${shown.where((s) => s.contains("<--")).join(", ")}');
    print(line);
  }
}

/// Compares two values that are the same quantity held at addresses this
/// file maps by hand, for the fields the shift does not cover.
void rowValues(String what, List<int> vs, int w) {
  if (vs.any((v) => v != vs[0])) {
    fail++;
    failures.add(what);
    print('  FAIL  ${what.padRight(52)} '
        '${[for (final v in vs) h(v, w)].join("/")}  <-- differs');
  } else {
    pass++;
    print('  ok    ${what.padRight(52)} ${h(vs[0], w)}');
  }
}

void main(List<String> args) {
  final root = Directory.current.path;
  final v5Sym = '$root/bernina_artista180/applicationv5/app.sym';
  final v5Img = args.contains('--image')
      ? args[args.indexOf('--image') + 1]
      : '/tmp/appv5_v1mode.bin';

  int symbol(String path, String name) {
    for (final l in File(path).readAsLinesSync()) {
      final p = l.trim().split(RegExp(r'\s+'));
      if (p.length >= 3 && p.last == name) return int.parse(p[0], radix: 16);
    }
    throw StateError('$path has no $name');
  }

  // The V1.47 application ROM. Its interrupt bodies are at the addresses
  // applicationv1/routines.json compares its own against, which is where
  // that reconstruction established them.
  final v1 = Side(
    'V1.47',
    '$root/bernina_artista180/artista180_v1_flat.bin',
    0x228F82,
    0x22A4EC,
    0,
    {
      'slotRec': 0x001158FE,
      'slotIdx': 0x00115C6E,
      'patRec': 0x00115A4E,
      'geomX': 0x000FFFFC,
      'geomY': 0x000FFFFD,
      'geomZ': 0x000FFFFE,
      'offRec': 0x0011EEEE,
      'msg8sub': 0x00110C92,
      'sub3n': 0x000FBDF0,
      'sub3x': 0x000FC1F2,
      'sub3y': 0x000FC1F3,
      'sub5x': 0x000FFFFA,
      'sub5y': 0x000FFFFB,
      'sub8len': 0x00100C66,
      'sub11tab': 0x000FBE0C,
    },
  );

  final v5 = Side(
    'v5',
    v5Img,
    symbol(v5Sym, '_isr_sci0_txi_body'),
    symbol(v5Sym, '_isr_sci0_rxi_body'),
    0x3DE,
    {
      'slotRec': 0x0011A25A,
      'slotIdx': 0x0011A660,
      'patRec': 0x0011A41A,
      'geomX': 0x001040BE,
      'geomY': 0x001040BF,
      'geomZ': 0x001040C0,
      'offRec': 0x0011F2D0,
      'msg8sub': 0x00114D5C,
      'sub3n': 0x000FFE80,
      'sub3x': 0x00100282,
      'sub3y': 0x00100283,
      'sub5x': 0x001040BC,
      'sub5y': 0x001040BD,
      'sub8len': 0x00104D46,
      'sub11tab': 0x000FFE9C,
      // Only applicationv5 has this: the seven identity bytes message 5
      // sub-code H'0D leaves behind, which is what module_generation reads.
      'reply': 0x00104C90,
    },
  );

  final sides = <Side>[v1, v5];
  if (args.contains('--also-v1')) {
    final p = '$root/bernina_artista180/applicationv1';
    sides.insert(
        1,
        Side('v1C', '/tmp/appv1_merged.bin', symbol('$p/app.sym', '_isr_sci0_txi_body'),
            symbol('$p/app.sym', '_isr_sci0_rxi_body'), 0, v1.data));
  }

  /// A fresh pair (or triple) of machines with the common ground laid: the
  /// module announced as a V1 one where that is a thing the build can know,
  /// and the geometry and tables seeded the same on every side.
  List<Machine> fresh({int geomX = 4, int geomY = 2, int geomZ = 7}) {
    final ms = [for (final s in sides) Machine(s)];
    for (final m in ms) {
      // "V01.48": only byte 2 decides, and the rest is what a module sends.
      if (m.side.data.containsKey('reply')) {
        const id = [0x56, 0x30, 0x31, 0x2E, 0x34, 0x38, 0x00];
        for (var i = 0; i < id.length; i++) {
          m.pokeAt(m.addrOf('reply') + i, 1, id[i]);
        }
      }
      m.pokeAt(m.addrOf('geomX'), 1, geomX);
      m.pokeAt(m.addrOf('geomY'), 1, geomY);
      m.pokeAt(m.addrOf('geomZ'), 1, geomZ);
      m.set('base', blockBase);
      m.set('plane', 1);
      m.set('blk', 0);
      m.set('sum', 0);
      m.pokeAt(m.addrOf('slotIdx'), 1, 0);
      // Every other input a length is computed from. These are the pairs
      // that are NOT a constant shift, so each has to be named on both
      // sides; an unseeded one reads whatever the two images happen to
      // hold there and makes a difference that means nothing.
      m.pokeAt(m.addrOf('msg8sub'), 1, 0x03); // message 8's own sub-code
      m.pokeAt(m.addrOf('sub3n'), 1, 0x04); // sub 3: a count and two sides
      m.pokeAt(m.addrOf('sub3x'), 1, 0x03);
      m.pokeAt(m.addrOf('sub3y'), 1, 0x02);
      m.pokeAt(m.addrOf('sub5x'), 1, 0x03); // sub 5: its own pair
      m.pokeAt(m.addrOf('sub5y'), 1, 0x04);
      m.pokeAt(m.addrOf('sub8len'), 2, 0x0001); // sub 8: a length outright
      m.pokeAt(m.addrOf('patRec'), 1, 0x05); // sub H'0B: through the record
      m.pokeAt(m.addrOf('sub11tab') + 0x05, 1, 0x02);
      // The bulk block itself, at one address for both. It starts a little
      // below the base, because the receive side's first byte can land
      // below it and an unseeded byte there would differ for no reason.
      for (var i = -0x10; i < 0x200; i++) {
        m.pokeAt(blockBase + i, 1, (i * 7 + 3) & 0xFF);
      }
    }
    return ms;
  }

  void txStep(List<Machine> ms, int msg, int sub, int idx,
      {int len = 0xFFFF}) {
    for (final m in ms) {
      m.set('state', 1);
      m.set('msg', msg);
      m.set('sub', sub);
      m.set('idx', idx);
      m.set('len', len);
      m.set('out', 0xEE); // a sentinel, so "not written" is visible
      m.set('src', 0xFFFFFFFF); // ditto: the two images differ at reset
      if (!m.call(m.side.txi)) {
        throw StateError('${m.side.name} transmit did not return'
            ' (msg $msg sub $sub index $idx)');
      }
    }
  }

  void rxStep(List<Machine> ms, int msg, int sub, int idx, int wire,
      {int len = 0xFFFF}) {
    for (final m in ms) {
      m.set('rstate', 1);
      m.set('rmsg', msg);
      m.set('rsub', sub);
      m.set('ridx', idx);
      m.set('rlen', len);
      m.set('rdst', 0xFFFFFFFF);
      if (!m.call(m.side.rxi, rx: wire)) {
        throw StateError('${m.side.name} receive did not return'
            ' (msg $msg sub $sub index $idx)');
      }
    }
  }

  print('comparing ${sides.map((s) => s.name).join(" vs ")}\n');

  // ---- 1. every message's header byte and announced length ---------------
  // Index 0 puts (message << 4) | sub-code on the wire and is fully
  // determined; index 1 is where almost every length is decided. The
  // payload is not compared here, because at index 1 most messages read a
  // table this file does not map -- the later parts do that, where it
  // matters.
  print('transmit: the header byte, then the length each message announces');
  for (var msg = 1; msg <= 0x0F; msg++) {
    final ms = fresh();
    txStep(ms, msg, 0, 0);
    row("message ${h(msg, 1)} index 0, the header", ms, ['out', 'state']);
    txStep(ms, msg, 0, 1);
    row("message ${h(msg, 1)} index 1, the length", ms, ['len', 'state']);
  }

  print('\ntransmit: message 5, every sub-code');
  for (var sub = 1; sub <= 0x0E; sub++) {
    final ms = fresh();
    txStep(ms, 5, sub, 0);
    row("sub-code ${h(sub, 1)} index 0, the header", ms, ['out', 'state']);
    txStep(ms, 5, sub, 1);
    row("sub-code ${h(sub, 1)} index 1, the length", ms, ['len', 'state']);
  }

  // ---- 2. message 2, the slot record, byte for byte ----------------------
  // The one message whose FIELDS move rather than its length. V1.47 reads
  // eleven bytes straight out of its record; applicationv5 holds the same
  // quantities in sixteen, with the placement pair as signed words on half
  // the step, and has to put them back the way a V1 module expects.
  print('\ntransmit: message 2, the slot record, every byte of the frame');
  {
    const body = [0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99];
    const placeX = 50, placeY = -50; // chosen to convert exactly
    final ms = fresh();
    for (final m in ms) {
      final rec = m.addrOf('slotRec');
      for (var i = 0; i < body.length; i++) {
        m.pokeAt(rec + i, 1, body[i]);
      }
      if (m.side.shift == 0) {
        m.pokeAt(rec + 0x09, 1, placeX & 0xFF);
        m.pokeAt(rec + 0x0A, 1, placeY & 0xFF);
      } else {
        m.pokeAt(rec + 0x0C, 2, (placeX * 2) & 0xFFFF);
        m.pokeAt(rec + 0x0E, 2, (placeY * 2) & 0xFFFF);
      }
    }
    txStep(ms, 2, 0, 0);
    row('index 0, the header and the length', ms, ['out', 'len', 'state']);
    for (var i = 1; i <= 0x0C; i++) {
      txStep(ms, 2, 0, i, len: 0x000B);
      row('index ${h(i, 1)}', ms, ['out', 'state']);
    }
  }

  // ---- 3. message 5 sub-code 4, the bulk block ---------------------------
  // The header shortened from eight bytes to six, so every index after it
  // moved and the payload offset with them. Both sides read the block
  // through the base pointer seeded above, at one address, so the bytes out
  // are comparable without mapping anything.
  print('\ntransmit: message 5 sub-code 4, the bulk block');
  {
    final ms = fresh();
    txStep(ms, 5, 4, 0);
    row('index 0, the header', ms, ['out', 'state']);
    for (var i = 1; i <= 0x0C; i++) {
      txStep(ms, 5, 4, i, len: 0xFFFF);
      row('index ${h(i, 1)}', ms, ['out', 'len', 'state', 'src']);
    }
    // The offset each side records (V1's H'11EEEE, this build's H'11F2D0)
    // is deliberately NOT compared. V1 folds the plane product into it and
    // V3 does not, so the two differ -- but nothing in any of the three
    // builds ever reads that longword back, so a comparison of it would
    // assert nothing and fail for it. The address it produced is compared
    // instead, which is the part that reaches memory.
  }

  // A zero-length block, which is where the two builds decide the frame is
  // over in different places: V1.47 ends it at index 2, V3.01 at the first
  // payload index. A V1 module is owed V1.47's answer.
  print('\ntransmit: sub-code 4 with nothing to send (geometry 4 x 0)');
  {
    final ms = fresh(geomY: 0);
    txStep(ms, 5, 4, 1);
    row('index 1, the length', ms, ['out', 'len', 'state']);
    txStep(ms, 5, 4, 2, len: 0x0000);
    row('index 2, where V1.47 ends the frame', ms, ['out', 'state']);
    txStep(ms, 5, 4, 3, len: 0x0000);
    row('index 3', ms, ['out', 'state']);
  }

  // ---- 4. receive: the lengths and the dispatch bound --------------------
  print('\nreceive: the length each message expects');
  for (var msg = 1; msg <= 0x0F; msg++) {
    final ms = fresh();
    rxStep(ms, msg, 0, 0, 0x00);
    row('message ${h(msg, 1)} index 0', ms, ['rlen', 'rstate']);
  }

  print('\nreceive: message 5, every sub-code');
  for (var sub = 1; sub <= 0x0E; sub++) {
    final ms = fresh();
    rxStep(ms, 5, sub, 0, 0x00);
    row('sub-code ${h(sub, 1)} index 0', ms, ['rlen', 'rstate']);
  }

  // ---- 5. receive: a whole message 2 frame, and where it lands -----------
  // The same wire bytes driven into both, then the record read back. The
  // records are different shapes, so what is compared is the quantities:
  // nine bytes as they are, and the placement pair as the word each build
  // keeps it in.
  print('\nreceive: message 2 driven as a whole frame');
  {
    const wire = [
      0x00, // index 1: the slot index
      0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07, 0x18, 0x29, // +0 .. +8
      0x3C, // index H'0A: the placement X, +60
      0xC4, // index H'0B: the placement Y, -60
    ];
    final ms = fresh();
    for (final m in ms) {
      for (var i = 0; i < 0x10; i++) {
        m.pokeAt(m.addrOf('slotRec') + i, 1, 0x00);
      }
    }
    rxStep(ms, 2, 0, 0, 0x20);
    row('index 0, the length', ms, ['rlen', 'rstate']);
    for (var i = 0; i < wire.length; i++) {
      rxStep(ms, 2, 0, i + 1, wire[i], len: 0x000B);
      row('index ${h(i + 1, 1)}, wire ${h(wire[i], 1)}', ms,
          ['rstate', 'ridx']);
    }
    // What arrived, read back as quantities rather than as bytes.
    for (var k = 0; k < 9; k++) {
      rowValues('record +${h(k, 1)} holds',
          [for (final m in ms) m.peekAt(m.addrOf('slotRec') + k, 1)], 1);
    }
    for (final pair in [('X', 0x09, 0x0C, 0x3C), ('Y', 0x0A, 0x0E, 0xC4)]) {
      final vs = <int>[];
      for (final m in ms) {
        final rec = m.addrOf('slotRec');
        if (m.side.shift == 0) {
          // V1.47 keeps a SIGNED byte and means ten of them per step, so
          // the same distance is twice the number -- sign and all.
          final b = m.peekAt(rec + pair.$2, 1);
          vs.add(((b >= 0x80 ? b - 0x100 : b) * 2) & 0xFFFF);
        } else {
          // applicationv5 keeps a signed word on half the step.
          vs.add(m.peekAt(rec + pair.$3, 2));
        }
      }
      rowValues('the placement ${pair.$1}, as the same distance', vs, 2);
    }
  }

  // ---- 6. receive: message 5 sub-code 4, the bulk block ----------------
  // The frame is a V1 one on both sides: length, plane, three geometry
  // bytes, then the payload. Both read the block through the base pointer
  // seeded here, at one address, so the destination each side computes is
  // directly comparable -- and that is the whole question, because the
  // receive offset does NOT shorten with V1's header the way the transmit
  // one does.
  print('\nreceive: message 5 sub-code 4, the bulk block');
  {
    const wire = [
      0x00, 0x04, // indices 1,2: a length of four
      0x01, // index 3: the plane
      0x03, 0x02, 0x07, // indices 4,5,6: the geometry
      0xAA, 0xBB, 0xCC, 0xDD, // indices 7..H'0A: the payload
    ];
    final ms = fresh();
    for (final m in ms) {
      m.set('rblk', 0);
      m.set('rbase', blockBase);
      m.set('rplane', 0);
    }
    rxStep(ms, 5, 4, 0, 0x54);
    row('index 0', ms, ['rlen', 'rstate']);
    for (var i = 0; i < wire.length; i++) {
      rxStep(ms, 5, 4, i + 1, wire[i], len: i == 0 ? 0xFFFF : 0x0004);
      row('index ${h(i + 1, 1)}, wire ${h(wire[i], 1)}', ms,
          ['rdst', 'rstate', 'rlen']);
    }
    for (var k = 0; k < 0x10; k++) {
      rowValues('the block at base+${h(k, 1)} holds',
          [for (final m in ms) m.peekAt(blockBase - 4 + k, 1)], 1);
    }
  }

  // And the same zero length, which V1 finishes at index 2.
  print('\nreceive: sub-code 4 with a length of nothing');
  {
    final ms = fresh();
    for (final m in ms) {
      m.set('rblk', 0);
      m.set('rbase', blockBase);
    }
    rxStep(ms, 5, 4, 1, 0x00);
    row('index 1, the length high byte', ms, ['rlen', 'rstate']);
    rxStep(ms, 5, 4, 2, 0x00, len: 0x0000);
    row('index 2, where V1.47 ends the frame', ms, ['rlen', 'rstate']);
  }

  print('\n$pass agreed, $fail differed');
  if (fail > 0) {
    print('\nwhat differed:');
    for (final f in failures) {
      print('  $f');
    }
  }
  exit(fail == 0 ? 0 : 1);
}
