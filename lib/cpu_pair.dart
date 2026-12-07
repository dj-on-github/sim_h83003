/// Two H8/3003s in one process, joined at an SCI channel and run on one
/// clock.
///
/// This is the answer to a measurement rather than an idea. Two simulators
/// in two processes, joined by a socket, can be made to keep the same time
/// -- see [PeerClock] -- but only by handshaking, and a handshake between
/// two operating-system processes costs what it costs: measured on this
/// host, about 240 a second however the waiting is written, a sleep, a yield
/// and a spin all landing on the same figure, because what is being waited
/// for is the other process being scheduled and its socket buffer flushed.
/// The pair advances one lead limit per handshake, so at the 4,096 cycles
/// the firmware's margins allow, two processes sew at about a megahertz
/// against the 11.0592 MHz of the hardware. Correct, and a tenth speed.
///
/// Nothing in that cost is about the simulation. It is all about the gap
/// between the processes. Put both CPUs in one process and the gap is gone:
/// there is no socket to flush, no scheduler to wait for, no clock record to
/// send and nothing to agree about, because the two cycle counters are two
/// fields in the same heap and the code that advances them is the same loop.
/// What was a four-thousand-cycle lead limit becomes the length of one
/// instruction, and it costs nothing to hold.
///
/// WHAT THIS IS NOT
///
/// It is not a replacement for the socket pair. Two processes are two
/// windows, two debuggers, two memory views and -- the real reason -- two
/// machines, so the socket remains the only way to run one end somewhere
/// else. This is the fast, exact, one-window case, and the two are meant to
/// coexist: see [SciConfig.holdClocks] for the other one.
///
/// It also knows nothing about sewing machines. A pair is two CPUs and the
/// channel that joins them; which firmware is in either one, and what
/// hardware hangs off it, is the caller's business. That is what lets the
/// machine-and-module pair live in the package that has both images while
/// the mechanism lives here with the chip.
///
/// STEPPING BY STATES, NOT BY INSTRUCTIONS
///
/// The obvious loop is one instruction each, and tool/pair_link.dart in the
/// module's checkout does exactly that. It is close enough to find a
/// protocol fault, and it is not close enough for a timeout: instructions on
/// this core run from two states to twenty-odd, so one-each lets the side
/// running cheaper instructions pull steadily ahead in the only unit the
/// firmware actually measures. State H'0D of the machine's module state
/// machine allows the module about 88,000 cycles to answer a request for the
/// next stitch; a pair that agrees about instructions and not about cycles
/// is a pair whose timeouts mean something slightly different at each end.
///
/// So [CpuPair.step] advances whichever side has the lower cycle count. The
/// two then never differ by more than the length of one instruction, which
/// is the tightest coupling available without modelling the bus cycle by
/// cycle, and about two orders of magnitude tighter than the socket version
/// can afford.
library;

import 'h8300h.dart';
import 'sci.dart';

/// A direct join between two SCI channels in the same process.
///
/// Each channel's transmit hook puts the byte straight into the other's
/// receive queue. The receiving channel then delivers it to its own firmware
/// no faster than the line rate it has been programmed to, so the pacing is
/// still the serial model's and not this class's: what is removed is the
/// transport, not the timing.
///
/// A known inaccuracy, inherited from the socket bridge and left alone on
/// purpose. [SciChannel.onTransmit] fires when the byte is loaded into the
/// shift register -- the start of the character -- and the receiving channel
/// makes it available as soon as its own receiver is free. Real hardware
/// sets RDRF at the *end* of the character, so a byte arrives here up to one
/// character time early: 1,920 states at 57,600 baud, against the 88,000 the
/// firmware's shortest window allows. It is the same error the socket pair
/// has, which is the point -- it means a difference in behaviour between the
/// two is attributable to the coupling rather than to the wire -- and it is
/// 2% of the margin either way. Fixing it would mean holding bytes until a
/// release cycle, and is worth doing only if something is ever seen to turn
/// on it.
///
/// While attached, the wire owns `onTransmit` on both channels. Anything
/// else that wants those bytes -- the SCI tab's bridge to a host port, say
/// -- has to be on a different channel, and a caller that joins the same
/// channel to two things gets whichever was installed last and no warning.
/// [detach] puts back what was there before.
class SciWire {
  SciWire(this.left, this.right) {
    _wasLeft = left.onTransmit;
    _wasRight = right.onTransmit;
    left.onTransmit = _fromLeft;
    right.onTransmit = _fromRight;
  }

  final SciChannel left;
  final SciChannel right;

  void Function(int byte)? _wasLeft;
  void Function(int byte)? _wasRight;

  /// Bytes carried, each way. The channels keep their own transmit logs for
  /// display; these are here so a caller can tell a silent link from a busy
  /// one without reasoning about either log's size limit.
  int leftToRight = 0;
  int rightToLeft = 0;

  int get bytes => leftToRight + rightToLeft;

  bool _attached = true;
  bool get attached => _attached;

  void _fromLeft(int b) {
    leftToRight++;
    right.receive([b]);
  }

  void _fromRight(int b) {
    rightToLeft++;
    left.receive([b]);
  }

  /// Unhooks both channels, putting back whatever was on them before.
  ///
  /// Each side is only restored if it is still ours, so a channel that has
  /// since been taken over by something else is left as that something else
  /// left it rather than being quietly unhooked.
  void detach() {
    if (!_attached) return;
    _attached = false;
    if (left.onTransmit == _fromLeft) left.onTransmit = _wasLeft;
    if (right.onTransmit == _fromRight) right.onTransmit = _wasRight;
  }

  /// Forgets the byte counts. The wire stays attached.
  void resetCounts() {
    leftToRight = 0;
    rightToLeft = 0;
  }
}

/// Why a pair is not running.
enum PairStop {
  /// Both sides are still going.
  running,

  /// A side ran an illegal instruction, or otherwise stopped for good. A
  /// sleeping CPU is not this: it is still waiting for an interrupt and its
  /// clock is still advancing, which is exactly what a CPU waiting on the
  /// SCI looks like.
  halted,

  /// A side reached an instruction breakpoint, a watch or a condition. The
  /// useful property of a pair: a breakpoint on one side stops the other
  /// within one instruction, so the far end of a conversation holds still
  /// while it is inspected instead of running its timeouts out.
  broke,
}

/// Two CPUs kept on one clock, and the channel that joins them.
///
/// [leader] is the one a caller already has -- the simulator window's own CPU
/// -- and [follower] is the second processor. The distinction is only about
/// who owns the run loop: [step] advances whichever side is behind, so
/// neither leads the other in any meaningful sense.
class CpuPair {
  CpuPair({
    required this.leader,
    required this.follower,
    required this.wire,
  });

  /// Builds the wire as well, from one channel on each side.
  ///
  /// The usual call. For the artista pair both channels are SCI0, because
  /// that is the connector on the back of the machine.
  factory CpuPair.join({
    required H8Cpu leader,
    required H8Cpu follower,
    int leaderChannel = 0,
    int followerChannel = 0,
  }) =>
      CpuPair(
        leader: leader,
        follower: follower,
        wire: SciWire(
          leader.sci[leaderChannel],
          follower.sci[followerChannel],
        ),
      );

  final H8Cpu leader;
  final H8Cpu follower;
  final SciWire wire;

  /// Why the pair stopped, and which side did it.
  PairStop stop = PairStop.running;
  H8Cpu? stoppedSide;

  bool get stopped => stop != PairStop.running;

  /// Which side stopped it, for a status line. Empty while running.
  String get stoppedName => stoppedSide == null
      ? ''
      : (stoppedSide == leader ? 'leader' : 'follower');

  /// How far the follower's clock is ahead of the leader's, in states.
  /// Negative when it is behind, which is the ordinary case between steps.
  int get skew => follower.cycles - leader.cycles;

  /// The largest absolute skew seen since the last [resetStats].
  ///
  /// Worth watching rather than assuming: it is the figure the socket pair
  /// has to spend a handshake to bound, and here it should stay inside the
  /// length of one instruction. A number in the thousands means something is
  /// stepping only one side.
  int worstSkew = 0;

  /// Instructions run on each side.
  int leaderSteps = 0;
  int followerSteps = 0;

  /// Clears the statistics. Does not touch either CPU or the wire.
  void resetStats() {
    worstSkew = 0;
    leaderSteps = 0;
    followerSteps = 0;
    wire.resetCounts();
  }

  /// Resets both CPUs and the counts, leaving the wire attached.
  ///
  /// Both counters go to zero, which is what makes them comparable at all:
  /// [H8Cpu.reset] zeroes [H8Cpu.cycles], so a pair reset together shares a
  /// datum and needs no offset of the kind the socket version carries.
  void reset() {
    leader.reset();
    follower.reset();
    // Bytes that were in flight belong to the run that is over. Nothing to
    // do about them here: [SciChannel.reset] empties the receive queues, and
    // a half-delivered character left in one would otherwise be read by the
    // firmware as the first byte of its first frame.
    stop = PairStop.running;
    stoppedSide = null;
    _resumeLeader = false;
    _resumeFollower = false;
    resetStats();
  }

  /// Advances the side whose clock is behind, by one instruction.
  ///
  /// Returns false when the pair has stopped, in which case nothing ran and
  /// [stop] says why. Safe to call again: it will keep returning false until
  /// [clearStop] or [reset].
  bool step() {
    if (stopped) return false;
    final side = skew <= 0 ? follower : leader;
    if (!_stepOne(side)) return false;
    final s = skew.abs();
    if (s > worstSkew) worstSkew = s;
    return true;
  }

  /// Runs until the leader's clock reaches [cycles], or the pair stops.
  ///
  /// The form a headless caller wants: a budget in the unit the firmware
  /// measures in, rather than in instructions, which are not the same thing
  /// on either side.
  void runToLeaderCycles(int cycles) {
    while (!stopped && leader.cycles < cycles) {
      if (!step()) return;
    }
  }

  /// Brings the follower up to the leader's clock.
  ///
  /// The form the simulator's run loop wants: it owns the leader -- it has
  /// the breakpoints, the pacing and the frame budget to honour -- and calls
  /// this after each batch of leader instructions. A batch is a few hundred
  /// states, so the follower is never more than that behind, against the
  /// 4,096 the socket version allows and the 88,000 the firmware's shortest
  /// window gives.
  ///
  /// Returns false if the follower stopped, which is the caller's signal to
  /// stop the leader too.
  bool catchUp() {
    if (stopped) return false;
    while (follower.cycles < leader.cycles) {
      if (!_stepOne(follower)) return false;
    }
    final s = skew.abs();
    if (s > worstSkew) worstSkew = s;
    return true;
  }

  /// Lets the pair run again after a breakpoint.
  ///
  /// The first instruction on each side is then allowed to execute even if
  /// it sits on a breakpoint, which is what makes Resume mean resume rather
  /// than stop again where it already is. The simulator's own run loop makes
  /// the same allowance for its own CPU.
  ///
  /// Only clears the stop, not the reason a halted CPU is halted: a side
  /// that ran an illegal instruction will stop again on the next step, which
  /// is the honest behaviour.
  void clearStop() {
    stop = PairStop.running;
    stoppedSide = null;
    _resumeLeader = true;
    _resumeFollower = true;
  }

  /// Whether the next instruction on each side may be one a breakpoint is
  /// set on. See [clearStop].
  bool _resumeLeader = false;
  bool _resumeFollower = false;

  /// One instruction on one side, with that side's stop conditions honoured
  /// the way the simulator's own run loop honours the leader's.
  bool _stepOne(H8Cpu cpu) {
    // A halted CPU does not advance its clock, so stepping it to catch up
    // would spin for ever. Checked before the breakpoint test because a
    // halt is the more serious of the two.
    if (cpu.halted && !cpu.sleeping) {
      stop = PairStop.halted;
      stoppedSide = cpu;
      return false;
    }
    final resuming = cpu == leader ? _resumeLeader : _resumeFollower;
    if (cpu == leader) {
      _resumeLeader = false;
    } else {
      _resumeFollower = false;
    }
    if (!resuming &&
        cpu.instrBreaks.isNotEmpty &&
        cpu.instrBreaks.contains(cpu.pc)) {
      stop = PairStop.broke;
      stoppedSide = cpu;
      return false;
    }
    cpu.clearBreakHit();
    cpu.step();
    if (cpu == leader) {
      leaderSteps++;
    } else {
      followerSteps++;
    }
    // A sleeping CPU is waiting for an interrupt and its clock is still
    // running, which is what a side waiting on the SCI looks like. Only a
    // halt that is not sleep ends the run.
    if (cpu.halted && !cpu.sleeping) {
      stop = PairStop.halted;
      stoppedSide = cpu;
      return false;
    }
    if (cpu.breakHit || cpu.conditionHit) {
      stop = PairStop.broke;
      stoppedSide = cpu;
      return false;
    }
    return true;
  }
}
