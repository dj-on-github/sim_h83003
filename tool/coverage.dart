// ignore_for_file: avoid_print — command-line tool; stdout is the UI.
// Which of the rebuilt routines any case actually enters.
//
// "583 of 1135 routines have cases" is not the coverage figure, because a
// routine named by no case may still be run by one: every screen body is
// reached through screen_dispatch, every drawing primitive through whatever
// draws. The figure that matters is which routines no case enters at all,
// and nothing could say that until this.
//
// A caveat that has to be read with the figure: gcc emits BOTH an inlined
// copy and an out-of-line body for an extern function it inlines at its one
// call site, and the out-of-line body is then dead. All seventy-one screen
// bodies read as never run for that reason while screen_dispatch runs their
// code inline. The figure is "was this out-of-line body executed", which is
// the best a symbol table supports; a name on the list is a question, not a
// finding.
//
// Runs each case's REBUILT side and marks every instruction address it
// executes, then reports the symbols none of whose instructions ran. Marking
// instructions rather than call targets is what makes it right: gcc inlines a
// routine called from one place, so every screen body would read as never
// entered when in fact screen_dispatch runs its code. Only the rebuilt side:
// the question is which of the C's routines are unverified.
//
//   dart run tool/coverage.dart <spec.json> [--steps N] [--every N]
//        [--rebuilt IMAGE] [--out FILE] [--partial FILE]
//        [--map NAME[,NAME...]]
//
// --rebuilt overrides the image the spec names. Without it a run reads
// /tmp/appv1_merged.bin, which tools/check.sh rewrites, so a long coverage
// run could be measuring a build several edits old -- silently, because
// app.sym is loaded from the tree and would be current.
//
// --every N runs one case in N, for a quick read. --steps is the CAP, not
// the limit: a case's own "steps" is honoured under it and "uncapped": true
// is exempt from it, the same three rules compare_routines applies. Before
// that, --partial's figures moved with the flag -- see the note at the
// stepping loop.
// --out writes the never-entered list to a file as well as summarising.
//
// --partial writes the OTHER half of the question, which is the one that
// finds untested arms: for every routine some case did enter, how much of
// it never ran. A routine whose cases all turn back at the first gate reads
// as entered and tells you nothing; this says so. The figure is in bytes
// from the symbol to the next one, not in instructions, which is close
// enough for a ratio and needs no disassembler. Inlining makes a routine's
// span read as partly dead when gcc put the body at the call site instead,
// so a high figure is a question, not a finding -- the same caveat the
// never-entered list carries.
//
// --map NAME goes one level further in: for a single routine it lists the
// runs of addresses inside its span that no case executed, longest first.
// That is the list a new case can be aimed at -- disassemble a run to see
// which arm it is.
//
// --own FILE asks tools/armgaps.py's question for every routine in one
// pass: not "did ANY case execute this byte" but "did a case belonging to
// this routine execute it". A case belongs to a routine when it names its
// symbol, or when the case's own name starts with the routine's -- the
// second rule is what every screen body needs, because gcc inlines the
// body into screen_dispatch and the case calls the dispatcher. The gap
// between the two answers is where nothing is AIMED: an arm reached only
// through some caller's case is compared, but no case asserts it, and
// that is where a V2 leftover can sit through a clean run.
//
// One kind of false report comes out of --own and nothing else: a THUNK.
// _isr_sci0_eri and _isr_sci0_txi read as nought of 38 bytes with 8 and
// 129 cases, because every one of those cases is named after the thunk and
// enters the _body directly, which is what a case should do. The thunk is
// a wrapper no case is meant to enter. A routine at nought of its span
// with cases to its name is this, not a finding.
//
// The second false report is a bare RTS after a tail-call JMP: gcc emits
// the epilogue and the tail call makes it unreachable, so a routine whose
// last statement is a call ends in two bytes nothing can run.
// motor_1_cycle, motor_2_cycle, motors_cycle_all and sew_variant_service
// are all of that kind -- each is a two-byte run at the very end of the
// span with a JMP in front of it, which is the shape to look for.

import 'dart:convert';
import 'dart:io';

import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/h8disasm.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/routine_compare.dart';

int hex(Object? v) =>
    v == null ? 0 : int.parse(v.toString().replaceAll("H'", ''), radix: 16);
String h6(int v) => "H'${v.toRadixString(16).toUpperCase().padLeft(6, '0')}";

Map<String, int> loadSymbols(String path) {
  final out = <String, int>{};
  for (final line in File(path).readAsLinesSync()) {
    final parts = line.trim().split(RegExp(r'\s+'));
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

/// How many bytes the instruction at [pc] occupies. Cached, because the
/// same addresses are stepped over millions of times.
final _width = <int, int>{};
int widthAt(H8Cpu cpu, int pc) =>
    _width[pc] ??= disassembleH8(cpu.mem.peek, pc).length;

bool isCall(H8Cpu cpu, int pc) {
  final b = cpu.mem.peek(pc);
  return b == 0x55 || b == 0x5C || b == 0x5D || b == 0x5E || b == 0x5F;
}

H8Cpu boot(List<int> image, int steps) {
  final cpu = H8Cpu();
  loadRawBinary(image, 0, cpu.mem.poke);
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

/// One booted machine, with the state to put it back between cases: the
/// same trick compare_routines uses, because booting 1.9M steps per case
/// would cost a day.
class Booted {
  Booted(this.cpu, this.state);
  final H8Cpu cpu;
  final List<int> state;
  Map<int, int>? live;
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
  if (argv.isEmpty) {
    print('usage: dart run tool/coverage.dart <spec.json> [--steps N]'
        ' [--every N] [--out FILE]');
    exit(2);
  }
  var steps = 4000000, every = 1;
  // The spec names /tmp/appv1_merged.bin, which tools/check.sh rewrites on
  // every run, so a coverage run that took the image from the spec could be
  // reading a build several edits old while app.sym beside it was current.
  // --rebuilt is the same flag compare_routines takes, and for the same
  // reason: give a parallel run its own image.
  String? rebuilt;
  String? out;
  String? partial;
  // --own answers tools/armgaps.py's question for every routine at once:
  // not "did anything execute this byte" but "did a case BELONGING TO THIS
  // ROUTINE execute it". The two are far apart, and the gap is where a V2
  // leftover can sit: an arm only ever run through some caller's case is
  // compared, but nothing is aimed at it, so it is nobody's assertion.
  // Running armgaps per routine costs a dart start-up each; this is one
  // pass.
  String? own;
  final map = <String>[];
  final rest = <String>[];
  for (var i = 0; i < argv.length; i++) {
    switch (argv[i]) {
      case '--steps':
        steps = int.parse(argv[++i]);
      case '--every':
        every = int.parse(argv[++i]);
      case '--out':
        out = argv[++i];
      case '--partial':
        partial = argv[++i];
      case '--map':
        map.addAll(argv[++i].split(',').map((n) => n.trim()));
      case '--rebuilt':
        rebuilt = argv[++i];
      case '--own':
        own = argv[++i];
      default:
        rest.add(argv[i]);
    }
  }
  final spec =
      json.decode(File(rest[0]).readAsStringSync()) as Map<String, dynamic>;
  final symbols = loadSymbols(spec['symbols'] as String);
  final image =
      File(rebuilt ?? spec['rebuiltImage'] as String).readAsBytesSync();
  final fills = spec['fills'] as Map<String, dynamic>? ?? const {};
  final cases = (spec['cases'] as List).cast<Map<String, dynamic>>();

  // One boot per distinct boot length, put back between cases.
  final booted = <int, Booted>{};
  // One byte per address over the application's code, marked as it runs.
  const codeFrom = 0x200000, codeTo = 0x240000;
  final ran_ = List<bool>.filled(codeTo - codeFrom, false);
  // The same array for the --own answer. One array is enough because the
  // spans do not overlap: a case marks only the addresses it runs inside
  // the span of the routine it belongs to, so a byte in routine X's span
  // is set only by X's own cases.
  final ownRan_ = own == null ? null : List<bool>.filled(codeTo - codeFrom, false);
  var ran = 0;

  // Where each routine's span starts and ends, by name. Built once.
  final sortedEarly = symbols.entries.toList()
    ..sort((a, b) => a.value.compareTo(b.value));
  final spanOf = <String, ({int from, int to})>{};
  for (var i = 0; i < sortedEarly.length; i++) {
    final from = sortedEarly[i].value;
    var to = from + 2;
    for (var j = i + 1; j < sortedEarly.length; j++) {
      if (sortedEarly[j].value > from) {
        to = sortedEarly[j].value;
        break;
      }
    }
    spanOf[sortedEarly[i].key] = (from: from, to: to);
  }
  // Longest name first, so "_module_sizes_screen" wins over "_module_s".
  final byLength = symbols.keys.where((n) => n.startsWith('_')).toList()
    ..sort((a, b) => b.length.compareTo(a.length));

  /// The routines a case belongs to: the symbol it calls, AND the symbol
  /// its NAME starts with. Both, not one or the other, which is the union
  /// tools/armgaps.py selects on -- and taking only the first of them gets
  /// real cases wrong in both directions.
  ///
  /// The name rule is what every screen body needs: gcc inlines the body
  /// into screen_dispatch, so a case named "screen_body_30 (box 1)" calls
  /// the dispatcher and the body has no case by symbol at all. The symbol
  /// rule is what the ISR bodies need: a case named "isr_sci0_txi msg=01"
  /// enters _isr_sci0_txi_body, and the name alone matches the shorter
  /// _isr_sci0_txi, which is the thunk.
  List<String> ownersOf(Map<String, dynamic> c) {
    final out = <String>[];
    final sym = (c['rebuilt'] as Map<String, dynamic>?)?['symbol'] as String?;
    if (sym != null && spanOf.containsKey(sym)) out.add(sym);
    final name = c['name'] as String? ?? '';
    for (final s in byLength) {
      if (name.startsWith(s.substring(1))) {
        if (!out.contains(s)) out.add(s);
        break;
      }
    }
    return out;
  }

  final ownCases = <String, int>{};

  for (var ci = 0; ci < cases.length; ci++) {
    if (ci % every != 0) continue;
    final c = cases[ci];
    final bootSteps = c['boot'] as int? ?? 0;
    final entry = booted.putIfAbsent(bootSteps, () {
      final fresh = boot(image, bootSteps);
      return Booted(fresh, fresh.saveState());
    });
    final cpu = entry.cpu;
    // Put the machine back the way the boot left it.
    cpu.mem.undoLog = null;
    final live = entry.live;
    if (live != null) {
      live.forEach(cpu.mem.poke);
      entry.live = null;
    }
    cpu.restoreState(entry.state);
    entry.live = <int, int>{};
    cpu.mem.undoLog = entry.live;

    // SEED FIRST, THEN FILL, which is the order compare_routines applies
    // them in: it builds the seed list from "seed" and then appends the
    // fill's ranges to the same list, so a key in both is the fill's value.
    // This had them the other way round, and a case whose fill overrides
    // its own seed -- hall_trim's H'119DE1 is one -- ran a different path
    // here than in the comparison, so its arm read as never covered while
    // the case was in fact taking it.
    (c['seed'] as Map<String, dynamic>? ?? const {})
        .forEach((k, v) => cpu.writeB(hex(k), hex(v)));
    seedFill(cpu, composeFill(c, fills));

    // The peripheral inputs, which the comparison sets through the models
    // rather than through memory: an A/D result register the CPU writes to
    // is overwritten by the converter, and the SCI receive register is
    // read-only to it. A case that asks for a reading or a received byte
    // took a different path here than in the comparison without these, so
    // its arm read as never covered. CaseInputs is the one copy of the
    // rule, so a key added there is honoured here too.
    CaseInputs.of(c).applyTo(cpu);

    final side = buildSide(c['rebuilt'] as Map<String, dynamic>, symbols);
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

    // The case's own limit, not a flat one. --steps used to be applied to
    // every case alike, and the figures --partial prints came out of
    // whatever it was set to: a run with --steps 10000000 put
    // hoop_nudge_screen at 186 of 210 bytes and module_switches_ask at 88
    // of 94, and nothing was wrong with either -- the cases that cover
    // those arms carry "steps": 400000000 and "uncapped": true, and the
    // flat cap stopped them in the middle of a module-link delay. A
    // coverage figure that moves with a command-line flag and says nothing
    // about it is worse than none, so the rule here is now the one
    // compare_routines uses: the case's "steps" if it has one, --steps as
    // the cap, and "uncapped": true exempt from the cap.
    var limit = (c['steps'] as int?) ?? 8000000;
    if (limit > steps && c['uncapped'] != true) limit = steps;

    final owned = <({int from, int to})>[];
    if (ownRan_ != null) {
      for (final o in ownersOf(c)) {
        owned.add(spanOf[o]!);
        ownCases[o] = (ownCases[o] ?? 0) + 1;
      }
    }

    var n = 0;
    while (cpu.pc != sentinel && n < limit) {
      final pc = cpu.pc;
      if (pc >= codeFrom && pc < codeTo) {
        // Mark the whole instruction, not just its first byte. Marking the
        // byte at the PC made every multi-byte instruction read as four
        // fifths dead, so "309 of 1728 bytes" was really 309 instructions
        // in a 1728-byte span -- a figure that looks like 18% coverage of
        // a routine whose arms are nearly all exercised. The length comes
        // from the disassembler, which is the only thing that knows it.
        final n = widthAt(cpu, pc);
        for (var a = pc; a < pc + n && a < codeTo; a++) {
          ran_[a - codeFrom] = true;
          if (ownRan_ != null) {
            for (final sp in owned) {
              if (a >= sp.from && a < sp.to) {
                ownRan_[a - codeFrom] = true;
                break;
              }
            }
          }
        }
      }
      cpu.step();
      n++;
    }
    ran++;
    if (ran % 200 == 0) {
      var hit = 0;
      for (final b in ran_) {
        if (b) hit++;
      }
      stderr.writeln('  $ran cases, $hit addresses executed');
    }
  }

  // A routine counts as run if any address from its own to the next
  // symbol's ran. The .L labels are kept out of the symbol list but their
  // addresses are inside their routine, so the boundaries come from the
  // sorted T/t symbols that ARE routines.
  final sorted = symbols.entries.toList()
    ..sort((a, b) => a.value.compareTo(b.value));
  final never = <String>[];
  for (var i = 0; i < sorted.length; i++) {
    final name = sorted[i].key;
    if (!name.startsWith('_')) continue;
    final from = sorted[i].value;
    var to = from + 2;
    for (var j = i + 1; j < sorted.length; j++) {
      if (sorted[j].value > from) {
        to = sorted[j].value;
        break;
      }
    }
    var hit = false;
    for (var a = from; a < to && a < codeTo; a++) {
      if (a >= codeFrom && ran_[a - codeFrom]) {
        hit = true;
        break;
      }
    }
    if (!hit) never.add('$name  ${h6(from)}');
  }
  never.sort();

  // The partial list: routines that ran, with how much of their span did
  // not. Built from the same boundaries as the never-entered list.
  final partialRows = <({String name, int from, int ran, int span})>[];
  for (var i = 0; i < sorted.length; i++) {
    final name = sorted[i].key;
    if (!name.startsWith('_')) continue;
    final from = sorted[i].value;
    var to = from + 2;
    for (var j = i + 1; j < sorted.length; j++) {
      if (sorted[j].value > from) {
        to = sorted[j].value;
        break;
      }
    }
    var hit = 0, span = 0;
    for (var a = from; a < to && a < codeTo; a++) {
      if (a < codeFrom) continue;
      span++;
      if (ran_[a - codeFrom]) hit++;
    }
    if (hit > 0 && hit < span) {
      partialRows.add((name: name, from: from, ran: hit, span: span));
    }
  }
  partialRows.sort((a, b) => (b.span - b.ran).compareTo(a.span - a.ran));
  if (partial != null) {
    final b = StringBuffer();
    for (final r in partialRows) {
      b.writeln('${(r.span - r.ran).toString().padLeft(6)}'
          ' ${r.ran.toString().padLeft(6)}/${r.span.toString().padLeft(6)}'
          '  ${h6(r.from)}  ${r.name}');
    }
    File(partial).writeAsStringSync(b.toString());
    print('${partialRows.length} routines ran in part;'
        ' the list is in $partial');
  }

  // --own: for every routine that has cases of its own, how much of its
  // span those cases never reached. A routine fully covered by the suite
  // and barely covered by its own cases is not wrong -- it is a routine
  // whose arms are reached from somewhere else -- but it is where nothing
  // is AIMED, and that is the half of the question "which cases fail"
  // leaves out.
  if (own != null) {
    final rows = <({String name, int from, int ran, int span, int cases})>[];
    for (final e in ownCases.entries) {
      final sp = spanOf[e.key]!;
      var hit = 0, span = 0;
      for (var a = sp.from; a < sp.to && a < codeTo; a++) {
        if (a < codeFrom) continue;
        span++;
        if (ownRan_![a - codeFrom]) hit++;
      }
      if (span > 0 && hit < span) {
        rows.add((
          name: e.key,
          from: sp.from,
          ran: hit,
          span: span,
          cases: e.value
        ));
      }
    }
    rows.sort((a, b) => (b.span - b.ran).compareTo(a.span - a.ran));
    final b = StringBuffer();
    for (final r in rows) {
      b.writeln('${(r.span - r.ran).toString().padLeft(6)}'
          ' ${r.ran.toString().padLeft(6)}/${r.span.toString().padLeft(6)}'
          '  ${r.cases.toString().padLeft(4)} cases'
          '  ${h6(r.from)}  ${r.name}');
    }
    File(own).writeAsStringSync(b.toString());
    print('${ownCases.length} routines have cases of their own;'
        ' ${rows.length} are not covered to the byte BY THOSE CASES'
        ' -- the list is in $own');
  }

  // --map: the unexecuted runs inside one routine's span, so a case can be
  // aimed at the arm that has never run rather than at the routine. The
  // address of a run is the first byte of it, which is an instruction
  // boundary only when the run starts where a branch went; feed it to
  // tool/disasm.dart to see the arm itself.
  for (final want in map) {
    final name = want.startsWith('_') ? want : '_$want';
    final at = symbols[name];
    if (at == null) {
      print('$name: no such symbol');
      continue;
    }
    var to = at + 2;
    for (final e in sorted) {
      if (e.value > at) {
        to = e.value;
        break;
      }
    }
    final runs = <({int from, int len})>[];
    var start = -1;
    for (var a = at; a <= to; a++) {
      final dead = a < to && a >= codeFrom && a < codeTo && !ran_[a - codeFrom];
      if (dead && start < 0) start = a;
      if (!dead && start >= 0) {
        runs.add((from: start, len: a - start));
        start = -1;
      }
    }
    var hit = 0;
    for (var a = at; a < to && a < codeTo; a++) {
      if (a >= codeFrom && ran_[a - codeFrom]) hit++;
    }
    print('$name  ${h6(at)}..${h6(to)}  $hit of ${to - at} bytes ran,'
        ' ${runs.length} runs never did');
    runs.sort((a, b) => b.len.compareTo(a.len));
    for (final r in runs) {
      print('  ${r.len.toString().padLeft(5)}  ${h6(r.from)}'
          '..${h6(r.from + r.len)}');
    }
  }

  final total = symbols.keys.where((n) => n.startsWith('_')).length;
  print('$ran cases run, $total routines in the symbol file,'
      ' ${total - never.length} entered, ${never.length} never');
  if (out != null) {
    File(out).writeAsStringSync('${never.join('\n')}\n');
    print('never-entered list written to $out');
  } else {
    for (final n in never) {
      print('  $n');
    }
  }
}
