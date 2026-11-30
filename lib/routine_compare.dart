// Comparing one rebuilt routine against the original it replaces.
//
// Most of the application is too deep in the call graph for any end-to-end
// check to reach: a routine three hundred calls below the main loop cannot
// be judged by looking at the screen. What can be done instead is to call
// the original and its replacement with equivalent inputs and compare what
// each one did — the value it handed back, and every byte of memory it
// changed.
//
// "Equivalent inputs" has to be spelled out per routine, because the two do
// not agree on where arguments go. The original was compiled to put the
// first in ER6 and the rest on the stack; the rebuild is compiled by GCC,
// which uses ER0, ER1 and ER2 and then the stack. So each case says where
// each side's arguments belong, and the harness places them.
//
// Memory is compared by snapshot rather than by naming ranges, so a routine
// that writes somewhere it should not is caught without anyone having to
// predict where. The application's own code region is excluded, since the
// two images differ there by construction.


import 'h8300h.dart';
import 'sci.dart';

/// Where one argument goes.
sealed class Placement {
  const Placement();
}

/// Into a register: `er[index]`, whole 32 bits.
class RegisterArg extends Placement {
  const RegisterArg(this.index, this.value);
  final int index;
  final int value;
}

/// Onto the stack, [size] bytes at [offset] above the stack pointer, where
/// offset 0 is the return address.
class StackArg extends Placement {
  const StackArg(this.offset, this.size, this.value);
  final int offset;
  final int size;
  final int value;
}

/// A case's whole fill: its base from the spec's "fills" table with the
/// case's own entries applied on top.
///
/// The fills in routines.json are shared out -- cases in a family have the
/// same key order and differ only in a few values, so the file keeps one
/// base per distinct key order and each case names it in "fillBase" and
/// carries only its overrides. A key the base already has keeps its place in
/// the order and takes the case's value; a key it does not have goes on the
/// end. Dart's maps keep insertion order and assigning to a key already
/// present leaves its place alone, which is the rule the fills were built
/// under -- and the order matters, because the same address named twice
/// takes the value named last.
///
/// A case with no "fillBase" carries its whole fill, as hand-written cases
/// do, and comes back unchanged.
Map<String, dynamic> composeFill(
    Map<String, dynamic> c, Map<String, dynamic> fills) {
  final over = c['fill'] as Map<String, dynamic>? ?? const {};
  final baseName = c['fillBase'] as String?;
  if (baseName == null) return over;
  final base = fills[baseName] as Map<String, dynamic>?;
  if (base == null) {
    throw StateError('case "${c['name']}" names fill "$baseName", '
        'which the spec does not have');
  }
  final out = <String, dynamic>{};
  base.forEach((k, v) => out[k] = over.containsKey(k) ? over[k] : v);
  over.forEach((k, v) => out.putIfAbsent(k, () => v));
  return out;
}

/// The peripheral inputs a case asks for, which a fill CANNOT set.
///
/// A case puts a machine into the state it wants by writing bytes, and for
/// plain RAM that is all it takes. A device register is the device's, not
/// memory's: the serial receive register and the A/D result registers are
/// read-only to the CPU, and a serial status flag can only be cleared by a
/// write, never raised. A case that names one of those addresses in its
/// "fill" sets NOTHING, and -- because both sides then read the same wrong
/// byte -- it passes. 111 cases in this tree named H'FFFFB5 to say which
/// byte had arrived and between them tested one value instead of twelve.
/// tool/deadseed.dart finds that class of case; these four keys are how a
/// case says it properly.
///
///   "analog":  {"CH": "VV"}   the voltage on an A/D pin
///   "reading": {"CH": "VV"}   a conversion that has already finished
///   "serial":  {"CH": "VV"}   the byte that has arrived
///   "ssr":     {"CH": "VV"}   the serial status flags, errors included
///
/// CH is the channel number in decimal, VV a hex byte.
class CaseInputs {
  const CaseInputs({
    this.analog = const {},
    this.reading = const {},
    this.serial = const {},
    this.ssr = const {},
    this.held = const {},
    this.itu = const {},
  });

  /// The five keys of one case, or nothing at all for a machine being put
  /// back the way the boot left it.
  factory CaseInputs.of(Map<String, dynamic> c) => CaseInputs(
        analog: c['analog'] as Map<String, dynamic>? ?? const {},
        reading: c['reading'] as Map<String, dynamic>? ?? const {},
        serial: c['serial'] as Map<String, dynamic>? ?? const {},
        ssr: c['ssr'] as Map<String, dynamic>? ?? const {},
        held: c['held'] as Map<String, dynamic>? ?? const {},
        itu: c['itu'] as Map<String, dynamic>? ?? const {},
      );

  static const none = CaseInputs();

  final Map<String, dynamic> analog;
  final Map<String, dynamic> reading;
  final Map<String, dynamic> serial;
  final Map<String, dynamic> ssr;

  /// Addresses whose READS answer a fixed byte for the whole run, whatever
  /// the routine writes to them. A seed cannot do this: the routine sets the
  /// address itself, after the seed, and then waits for an interrupt to put
  /// it back. `link_send_start` puts H'01 in H'11EEC0 and only the receive
  /// interrupt clears it, so `link_wait_idle` spends its hundred passes and
  /// answers nought -- and everything past it in nine routines is out of
  /// reach of any case. The same shape turns up with a different clock in
  /// `foot_zero`, which sets H'110D2E to 500 and loops until the word goes
  /// negative, and with a different mechanism in `module_park`, where a
  /// block fill walks over H'FFFED3 between the seed and the test.
  ///
  /// It is applied to BOTH sides, so a difference in the code it unlocks
  /// still shows; what it costs is that the arm taken is the one chosen
  /// here, not one the case argued its way into.
  ///
  /// It is only SOUND for a byte whose value the code cannot restore for
  /// itself. H'11EEC0 and H'11EED8 qualify -- `link_send_start` raises them
  /// and only the receive interrupt clears them, so nought is a state the
  /// machine really reaches. H'110C8E does NOT: it is written in 65 places
  /// and read in 142, a working flag whose own writes the hold throws away,
  /// and nought for a whole run is a state it cannot be in. It is held
  /// anyway, because `link_wait_idle` tests it and nothing else opens that
  /// door, and the four module_sew_screen cases that disagree under it are
  /// left OUT of the suite rather than excluded inside it. See
  /// analysis/failure_kinds.md for the measurement that drew that line.
  final Map<String, dynamic> held;

  /// Timer status flags, per ITU channel. The timer sets these and a CPU
  /// write can only clear them, so a case that wants a handler to see a
  /// compare-match has to put it into the model -- exactly as [ssr] does
  /// for the serial receiver.
  ///
  /// `"itu": {"1": "01"}` raises IMFA on channel one, which is the bit
  /// module_service_tail tests at H'FFFF71 before calling link_shut_down.
  /// A `held` on that address cannot do it: readB asks the ITU model
  /// before externalInputs, and CaseInputs refuses such a hold outright.
  final Map<String, dynamic> itu;

  int get _count =>
      analog.length + reading.length + serial.length + ssr.length +
      held.length + itu.length;
  bool get isEmpty => _count == 0;

  void applyTo(H8Cpu cpu) {
    int hex(dynamic v) => v is int ? v : int.parse(v as String, radix: 16);

    analog.forEach((channel, value) {
      cpu.adc.setInput8(int.parse(channel), hex(value));
    });
    // A conversion that has already FINISHED, which is what the
    // adc_read_sensor_* family actually reads -- each one starts the next
    // channel and returns the previous channel's answer, so setting the pin
    // above does nothing for it.
    reading.forEach((channel, value) {
      cpu.adc.setResult8(int.parse(channel), hex(value));
    });
    serial.forEach((channel, value) {
      _channel(cpu, channel).rdr = hex(value);
    });
    // The status register's flags are set by the receiver, and a CPU write
    // can only clear them, so an error a case wants the handler to see has
    // to be put into the model.
    ssr.forEach((channel, value) {
      _channel(cpu, channel).ssr = hex(value);
    });
    for (final ch in cpu.sci) {
      ch.syncToMemory();
    }
    itu.forEach((channel, value) {
      cpu.itu.channels[int.parse(channel)].tsr |= hex(value);
    });
    // Every case gets the machine with exactly ITS held addresses and no
    // others. Removing first is not tidiness: the booted machine is CACHED
    // and handed to case after case, and _restoreBooted puts memory and
    // registers back but knows nothing about these, so appending would
    // leave one case's held address answering for every case after it.
    cpu.externalInputs.removeWhere((e) => e.name.startsWith(_heldTag));
    held.forEach((address, value) {
      final at = int.parse(address, radix: 16);
      final name = '$_heldTag H\'${address.toUpperCase()}';
      _refuseIfShadowed(cpu, at, address);
      if (value is List) {
        // A SEQUENCE, one entry per read, the last repeating for ever.
        // service_dispatch needs it and nothing else can give it: the
        // dispatch switches on H'FFFEC5 and the handler then waits on the
        // same byte, so it is wanted different on two reads, and no
        // constant and no mask can do that.
        //
        // Soundness is not assumed, it is CHECKED by the comparison. The
        // index advances on reads of this address, and if the two sides
        // read it a different number of times they see different values,
        // take different paths and the case fails. An unsound sequence is
        // therefore loud, not silent -- which is why it is safe to try one
        // and read the answer.
        //
        // But it is only sound where NOTHING reads the byte between the
        // routine's entry and the loop that waits on it, and that is a
        // sharper condition than it sounds. Seven service_dispatch cases
        // were written, passed alone, passed after twenty of their own
        // neighbours, and one of them FAILED in a run of eight thousand:
        // the booted machine is cached and handed from case to case, its
        // peripheral state drifts, and how often loop_tick() and
        // service_readings() read H'FFFEC5 before the switch drifts with
        // it. The index then reaches the switch off by one and the two
        // sides, drifting differently, part company. They were backed out.
        //
        // So: check a sequence case in a LONG run, not only on its own.
        // module_switches_toggle's and module_switches_ask's pass that
        // test -- byte for byte identical either way -- because
        // link_wait_idle's reads are its own logic's.
        cpu.externalInputs.add(_SequencedInput(
          name: name,
          base: at,
          values: [for (final v in value) hex(v)],
        ));
        return;
      }
      if (value is Map) {
        // {"clear": "23"} holds only those BITS down and lets the rest of
        // the byte through, which for a working flag is the honest form:
        // H'110C8E's bits 01, 02 and 20 are the ones link_wait_idle tests
        // and the ones the receive interrupt would clear, and its other six
        // carry things the hold has no business discarding.
        cpu.externalInputs.add(_MaskedInput(
          name: name,
          base: at,
          cpu: cpu,
          clear: hex(value['clear']),
        ));
        return;
      }
      cpu.externalInputs.add(ExternalInputs(
        name: name,
        base: at,
        size: 1,
      )..value = hex(value));
    });
  }

  static const _heldTag = 'held';

  /// Throws if a peripheral model answers for [at], because `held` would
  /// then do NOTHING and do it silently.
  ///
  /// readB asks the ITU, the DMAC, the A/D, the ports, the keypad and the
  /// SCI channels BEFORE it looks at externalInputs, so a hold on one of
  /// their registers never takes effect. H'FFFF71 is ITU1's status
  /// register: a hold on it was written, run against all 43
  /// embroidery_service cases, and reported as having "bought nothing" --
  /// when in truth it had never been consulted. deadseed.dart does not
  /// catch this either, because it asks whether a WRITE sticks and these
  /// addresses take writes perfectly well.
  ///
  /// The probe is a temporary entry with a value the address cannot be
  /// holding, read once and removed. One read of a peripheral register is
  /// the same thing the routine under test is about to do anyway.
  static void _refuseIfShadowed(H8Cpu cpu, int at, String address) {
    const probe = 0x5A;
    final mark = ExternalInputs(name: '\$_heldTag probe', base: at, size: 1)
      ..value = probe;
    cpu.externalInputs.add(mark);
    final got = cpu.readB(at);
    cpu.externalInputs.remove(mark);
    if (got != probe) {
      throw FormatException(
          'held names H\'$address, which a peripheral model answers for '
          '(a read returned H\'${got.toRadixString(16).toUpperCase()} '
          'where the hold said H\'5A). readB asks the ITU, DMAC, A/D, '
          'ports, keypad and SCI before externalInputs, so the hold would '
          'be ignored without a word. Hold a plain memory address, or give '
          'the peripheral model what it needs instead.');
    }
  }


  static SciChannel _channel(H8Cpu cpu, String channel) =>
      int.parse(channel) == 0 ? cpu.sci0 : cpu.sci1;
}

/// An address whose reads answer what memory holds with some bits forced
/// down. [ExternalInputs] answers a fixed byte, which for a flag the code
/// writes and reads back throws away everything it was keeping there; this
/// keeps the rest of the byte and clears only what the case asked for.
class _MaskedInput extends ExternalInputs {
  _MaskedInput({
    required super.name,
    required super.base,
    required this.cpu,
    required this.clear,
  }) : super(size: 1);

  final H8Cpu cpu;
  final int clear;

  // mem.peek is the raw byte, so there is no way back into readB from here.
  @override
  int? get value => cpu.mem.peek(base) & ~clear & 0xFF;

  @override
  set value(int? v) {}
}

/// An address whose reads answer each entry of a list in turn, the last
/// repeating. See the `held` doc comment for why this exists and why an
/// unsound use of it fails loudly rather than passing quietly.
class _SequencedInput extends ExternalInputs {
  _SequencedInput({
    required super.name,
    required super.base,
    required this.values,
  }) : super(size: 1);

  final List<int> values;
  int _at = 0;

  @override
  int? get value {
    final v = values[_at];
    if (_at < values.length - 1) _at++;
    return v;
  }

  @override
  set value(int? v) {}
}

/// A byte to place in memory before the call, on both sides.
class Seed {
  const Seed(this.address, this.value);
  final int address;
  final int value;
}

/// One side of a comparison: which routine, and how to call it.
class RoutineSide {
  const RoutineSide({
    required this.address,
    this.args = const [],
    this.resultRegister,
    this.resultWidth = 4,
    this.resultRegisterLow,
    this.flagMask = 0,
  });

  final int address;
  final List<Placement> args;

  /// The register the result comes back in — ER6 for the original's
  /// convention, ER0 for GCC's. Null for a routine that returns nothing:
  /// the two will leave different rubbish in their scratch registers and
  /// comparing it would fail every time for no reason.
  final int? resultRegister;

  /// How much of that register is the result: 1 for a byte returned in the
  /// low half, 2 for a word, 4 for a longword. A routine returning a byte
  /// leaves the rest of the register as working space, so comparing all of
  /// it would fail on rubbish.
  final int resultWidth;

  /// The second register of a PAIR, holding the low half of a 64-bit result.
  /// The double-precision runtime hands its results back this way -- the
  /// original in ER0:ER1, GCC in ER0:ER1 as well for a long long -- and one
  /// register is not enough to say whether such a routine is right.
  /// Null when the result is not a pair.
  final int? resultRegisterLow;

  /// Which CCR bits are part of the answer, as a mask over
  /// `I UI H U N Z V C` (bit 7 down to bit 0). Zero means the flags say
  /// nothing and are not compared, which is the case for almost everything:
  /// two routines that agree on memory and registers will still leave
  /// different flags behind, because they got there by different
  /// instructions.
  ///
  /// It matters for the routines that return their answer IN the flags and
  /// nowhere else -- H'2010AC, the double compare, is the reason this
  /// exists: it wraps its whole body in STC/LDC and the caller branches on
  /// what it left.
  final int flagMask;
}

/// What happened when a routine ran.
class RoutineRun {
  RoutineRun({
    required this.steps,
    required this.result,
    required this.writes,
    required this.returned,
    this.resultLow,
    this.flags,
  });

  final int steps;
  final int? result;

  /// The low half of a 64-bit result, when the side named a register pair.
  final int? resultLow;

  /// The CCR bits the side asked for, already masked. Null when it asked
  /// for none.
  final int? flags;

  /// Address to value, for every byte the routine changed.
  final Map<int, int> writes;
  final bool returned;
}

/// The outcome of comparing two runs.
class RoutineComparison {
  RoutineComparison(this.name, this.original, this.rebuilt, this.differences,
      {this.neitherReturns = false, this.expectDiffer = const {}});

  final String name;

  /// Set by a case that says BOTH sides are expected to sit in a wait and
  /// never come back, which is a real machine state and not a fault: 36
  /// cases wait on a link reply or a panel key the harness does not supply.
  /// Without this they can never pass, because [passed] wants both sides
  /// returned -- so they sat in the FAIL column asserting nothing at all.
  ///
  /// With it they assert the one thing that is worth asserting: that
  /// NEITHER side came back. If a change lets one of them out of the wait
  /// while the other still waits, that is a divergence and it fails.
  ///
  /// It does NOT compare what they wrote, and the reason matters. A side
  /// that does not return has its write log thrown away -- see `writes:
  /// returned ? _writesFromLog(...) : const {}` in [_run] -- so both
  /// write-sets are empty by construction and `differences.isEmpty` is
  /// true whatever happened. Checking it here would read like a second
  /// assertion and be worth nothing. Collecting the writes instead was
  /// considered and left alone: a run cut off at the step cap stops
  /// wherever it stops, and the two sides reach different points in the
  /// same loop, so the comparison would be sound only as long as both
  /// happened to finish a whole pass.
  final bool neitherReturns;
  final RoutineRun original;
  final RoutineRun rebuilt;

  /// Addresses whose final value differs, with both values.
  final Map<int, (int, int)> differences;

  /// True when neither side reports a result, or both report the same one.
  /// A register pair has to agree in both halves.
  bool get resultsMatch {
    final o = original.result, n = rebuilt.result;
    if (o != null && n != null && o != n) return false;
    final ol = original.resultLow, nl = rebuilt.resultLow;
    if (ol != null && nl != null && ol != nl) return false;
    return true;
  }

  /// True when neither side asked for flags, or both agree on the bits they
  /// did ask for.
  bool get flagsMatch {
    final o = original.flags, n = rebuilt.flags;
    if (o == null || n == null) return true;
    return o == n;
  }

  /// Addresses a case says MUST differ, with the value the ORIGINAL left
  /// there -- or -1 for an address the original did not write at all.
  ///
  /// For a difference that is understood and irreducible. screen_body_2B
  /// reaches message_show_held through sew_settings_screen with an
  /// UNINITIALISED local: V1 leaves the index slot as the caller's frame
  /// left it and only a hit writes it, which the C reproduces faithfully.
  /// The two then latch different garbage -- H'403C against H'5888 -- and
  /// paint different boxes. Nothing can equalise it: the garbage is written
  /// during the routine by its own drawing, not left in the stack
  /// beforehand (a fill of H'00 and one of H'5A over the whole frame region
  /// change neither value).
  ///
  /// So the case asserts the difference instead of failing on it. The set
  /// of differing addresses must be EXACTLY these, and the original's value
  /// at each must be exactly this -- V1 is immutable, so those are stable
  /// facts. The rebuild's values are printed but not pinned, because gcc's
  /// frame garbage moves with codegen and a real change would show as a
  /// fifth address or a changed value on V1's side.
  ///
  /// This is not `exclude`, which hides an address, and not `expectFail`,
  /// which inverts a case and would let ANY difference pass.
  final Map<String, dynamic> expectDiffer;

  /// True when the differences are exactly the ones the case expects.
  bool get differsAsExpected {
    if (expectDiffer.isEmpty) return false;
    final want = <int, int>{
      for (final e in expectDiffer.entries)
        int.parse(e.key, radix: 16):
            e.value == '-' ? -1 : int.parse(e.value as String, radix: 16),
    };
    if (differences.length != want.length) return false;
    for (final e in want.entries) {
      final got = differences[e.key];
      if (got == null || got.$1 != e.value) return false;
    }
    return true;
  }

  bool get bothReturned => original.returned && rebuilt.returned;

  /// True when the case said neither side would return and neither did.
  bool get waitedAsExpected =>
      neitherReturns && !original.returned && !rebuilt.returned;

  // The result register, the flags and the writes all say nothing about a
  // run that never reached its return, so the expectation is just that
  // neither side did.
  bool get passed => neitherReturns
      ? waitedAsExpected
      : bothReturned &&
          resultsMatch &&
          flagsMatch &&
          (expectDiffer.isEmpty ? differences.isEmpty : differsAsExpected);
}

/// Runs routines and compares them.
class RoutineComparer {
  RoutineComparer({
    this.sentinel = 0x00FFF800,
    this.stackPointer = 0x00FFF600,
    this.stepLimit = 8000000,
    this.excluded = const [(0x200000, 0x251000)],
  });

  /// Where a call is made to return to, so the harness knows it has finished.
  final int sentinel;
  final int stackPointer;
  final int stepLimit;

  /// Address ranges left out of the memory comparison. The application's
  /// code region is here by default: the two images hold different code
  /// there, and a routine that writes to itself is not what is being looked
  /// for.
  final List<(int, int)> excluded;

  /// How far below the stack pointer to ignore. A routine's own frame lives
  /// there, and the two sides push different things in different orders, so
  /// what is left behind differs for reasons that say nothing about whether
  /// the routine is right.
  static const int frameDepth = 0x2000;

  bool _isExcluded(int addr) {
    if (addr < stackPointer + 0x20 && addr >= stackPointer - frameDepth) {
      return true;
    }
    for (final (from, to) in excluded) {
      if (addr >= from && addr < to) return true;
    }
    return false;
  }

  /// What a run changed, from the memory's own undo log: every address it
  /// wrote, against the value that was there before the first write. An
  /// address written and then written back to what it held is not a change
  /// and does not appear.
  ///
  /// This used to be done by copying every allocated byte before the run and
  /// comparing every allocated byte after it -- four megabytes each way, for
  /// a routine that usually touches a few dozen bytes. The log is exact and
  /// costs nothing when nothing is written.
  Map<int, int> _writesFromLog(H8Cpu cpu, Map<int, int> log) {
    final writes = <int, int>{};
    log.forEach((addr, was) {
      final now = cpu.mem.peek(addr);
      if (now != was && !_isExcluded(addr)) writes[addr] = now;
    });
    return writes;
  }

  void _place(H8Cpu cpu, Placement p) {
    switch (p) {
      case RegisterArg(:final index, :final value):
        cpu.er[index] = value;
      case StackArg(:final offset, :final size, :final value):
        for (var i = 0; i < size; i++) {
          cpu.mem.poke(
              stackPointer + offset + i, (value >> (8 * (size - 1 - i))) & 0xFF);
        }
    }
  }

  /// Calls [side] on an already-prepared machine.
  ///
  /// [afterSeed] runs once the seeds are in and before the call. The
  /// peripheral inputs go there as well as into the machine's preparation,
  /// because a seed is a write and a blanket one can undo them: the fill
  /// that zeroes the whole serial register block ends with H'FFFFB4, so a
  /// case asking for a framing error through "ssr" would have had it
  /// cleared again a moment later. Applying them last makes the case's own
  /// request win, and applying them twice costs nothing -- every one of
  /// them is an assignment.
  RoutineRun run(H8Cpu cpu, RoutineSide side, List<Seed> seed,
      {void Function(H8Cpu)? afterSeed}) {
    for (final s in seed) {
      cpu.writeB(s.address, s.value);
    }
    afterSeed?.call(cpu);

    for (var i = 0; i < 4; i++) {
      cpu.mem.poke(stackPointer + i, (sentinel >> (8 * (3 - i))) & 0xFF);
    }
    for (final a in side.args) {
      _place(cpu, a);
    }
    cpu.er[7] = stackPointer;
    cpu.pc = side.address;

    // A caller may already be logging -- the comparer's tool keeps one
    // running so it can put a borrowed machine back. Chain rather than
    // clobber: this run gets a log of its own for the diff, and afterwards
    // everything in it is folded into the outer one, keeping whichever old
    // value was seen first.
    final outer = cpu.mem.undoLog;
    final log = <int, int>{};
    cpu.mem.undoLog = log;

    var steps = 0;
    while (cpu.pc != sentinel && steps < stepLimit) {
      cpu.step();
      steps++;
    }
    final returned = cpu.pc == sentinel;
    cpu.mem.undoLog = outer;
    if (outer != null) {
      log.forEach((addr, was) => outer.putIfAbsent(addr, () => was));
    }

    return RoutineRun(
      steps: steps,
      result: side.resultRegister == null
          ? null
          : cpu.er[side.resultRegister!] &
              (side.resultWidth == 1
                  ? 0xFF
                  : side.resultWidth == 2
                      ? 0xFFFF
                      : 0xFFFFFFFF),
      resultLow: side.resultRegisterLow == null
          ? null
          : cpu.er[side.resultRegisterLow!] & 0xFFFFFFFF,
      flags: side.flagMask == 0 ? null : cpu.ccr & side.flagMask,
      writes: returned ? _writesFromLog(cpu, log) : const {},
      returned: returned,
    );
  }

  /// Compares two runs of the same routine.
  RoutineComparison compare(String name, RoutineRun original,
      RoutineRun rebuilt,
      {bool neitherReturns = false,
      Map<String, dynamic> expectDiffer = const {}}) {
    final differences = <int, (int, int)>{};
    final addresses = {...original.writes.keys, ...rebuilt.writes.keys};
    for (final a in addresses) {
      final o = original.writes[a];
      final n = rebuilt.writes[a];
      // A byte one side wrote and the other did not is a difference only if
      // the values differ; writing back the value that was already there is
      // invisible either way.
      if (o != n) differences[a] = (o ?? -1, n ?? -1);
    }
    return RoutineComparison(name, original, rebuilt, differences,
        neitherReturns: neitherReturns, expectDiffer: expectDiffer);
  }
}
