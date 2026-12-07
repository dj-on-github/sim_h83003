// Holding two simulators' clocks together, so that neither of them has to
// hold to the wall clock.
//
// WHY PACING TO REAL TIME DOES NOT WORK
//
// Two simulators bridged at the SCI are one machine with a cable down the
// middle, and the firmware at each end measures the other's answers in its
// own cycles. State H'0D of the artista's module state machine asks for the
// next stitch and waits about 88,000 cycles for the reply; the module
// restarts a 524,288-cycle byte timeout on every byte it receives. Those
// numbers are in each end's own clock, so the pair only behaves if the two
// clocks keep the same time.
//
// The obvious way to arrange that is to pace both to the clock the hardware
// runs at -- 11.0592 MHz -- and that is what this simulator did. It has a
// flaw that only shows up on a host that cannot keep up: a target it cannot
// reach is not a target, it is a ceiling, and the end that falls short does
// so silently. Measured over three hundred budgets of the pair, the module
// got through 521,820 cycles where the machine managed 407,277. Pace both to
// 8 MHz on a host that can only deliver 6 and the fast end still gets 8; the
// slow end gets 6; and the machine's 88,000-cycle window now covers 66,000
// of the module's cycles, which is not enough for the module to answer in.
// The link fails, and nothing in either window says why, because each end is
// doing exactly what it was told.
//
// WHAT THIS DOES INSTEAD
//
// Each end tells the other where its cycle counter has got to, and will not
// run more than [PeerClock.leadLimit] cycles ahead of the last figure it
// heard. Whichever end is faster waits for the slower one, so the two clocks
// stay within a known distance of each other no matter what the hosts are
// doing. The pair then runs at the speed of the slower host instead of
// failing, which is the difference between a simulator that is slow and one
// that is wrong.
//
// Three things follow from it that are worth having in their own right:
//
//   * The wall clock stops mattering. Nothing has to be paced to anything,
//     so "the computer is not fast enough" is no longer a correctness
//     problem; see pacedRunHz in sci_bridge.dart, which stands down when
//     this is running.
//   * It works over a network. The two ends can be on different machines,
//     because what they agree about is cycles and not time.
//   * Pausing one end pauses the other. A breakpoint in the module stops
//     the machine within [PeerClock.leadLimit] cycles, which is how you
//     debug one side of a conversation.
//
// Nothing here touches a socket. The caller is given bytes to send and hands
// over bytes that arrived, so this can be tested without a network and can
// run over whatever the bridge happens to be.

import 'dart:typed_data';

/// One end of a clock agreement between two simulators.
class PeerClock {
  PeerClock({this.leadLimit = defaultLeadLimit, this.reportEvery = 512});

  /// How far ahead of the far end this end may run, in cycles.
  ///
  /// It has to be small next to the shortest thing the firmware measures
  /// across the link and large next to the cost of telling the other end
  /// where you are. The shortest is state H'0D's wait for the module's
  /// reply: 86,500 cycles at its shortest, against an exchange that has been
  /// seen to take 80,442, so the margin in the worst case measured is about
  /// 6,000 cycles. Skew eats that margin directly -- an end that is 6,000
  /// cycles ahead has spent the whole of it -- so the limit wants to be a
  /// fraction of it rather than a share of it.
  ///
  /// 4,096 is two thirds of that worst margin and under one percent of the
  /// module's byte timeout.
  ///
  /// It cannot usefully be made much larger, and that is the real limit on
  /// this whole mechanism. What it costs is throughput: the pair advances
  /// one lead limit per handshake between the two processes, and a handshake
  /// is not cheap. Measured on two Dart processes on one host, the pair gets
  /// through about 240 of them a second however the waiting is written --
  /// a sleep, a yield, a spin -- because what is being waited for is the
  /// other operating-system process being scheduled and its socket buffer
  /// flushed. 240 handshakes of 4,096 cycles is about a megahertz, against
  /// the 11.0592 MHz the hardware runs at, so a pair held this way sews at
  /// something like a tenth speed. Correct, and slow.
  ///
  /// Raising the limit to buy the speed back spends the margin it was there
  /// to protect: at 32,768 the pair would run at eight megahertz and lose
  /// step requests, which is the fault this was meant to cure. So the limit
  /// stays where the firmware's timing puts it, and the slowness is the
  /// price of the guarantee -- which is why [SciConfig.holdClocks] is off
  /// unless asked for, and why two CPUs in one process, cycle-coupled with
  /// no sockets between them, is the better answer where it is available.
  static const int defaultLeadLimit = 4096;

  /// Cycles this end may run between reports of where it has got to.
  ///
  /// A quarter of the lead limit, so the far end's picture is never more
  /// than a quarter of the limit out of date. Sending is cheap -- nine bytes
  /// -- and the yield that gets them onto the socket is about 8us, which is
  /// the real cost.
  int reportEvery;

  int leadLimit;

  int? _peer;

  /// What to take off this end's counter to put it in the far end's terms.
  ///
  /// The two counters have nothing to do with each other. Each starts at
  /// nought when its own processor was last reset, and the two simulators
  /// are started by hand, a minute or several apart. Gating on the raw
  /// figures would have the end that was started first held still for as
  /// long as it had been running -- which looks exactly like a hang, and is
  /// how the first version of this behaved.
  ///
  /// What both ends actually measure is intervals, so a constant offset
  /// between the counters costs nothing. This is that offset, taken the
  /// moment the two ends first hear each other, and taken again if either
  /// counter goes backwards -- which is what a Reset in one of the windows
  /// looks like from the other.
  int _offset = 0;
  int? _lastMine;

  int _reportedAt = 0;

  /// Set when the next [report] must go out whatever the interval says.
  ///
  /// A link that has just come up has a far end gating on a figure it has
  /// not got, and the interval is measured from a cycle count that belongs
  /// to the last link. Waiting out an interval before saying anything would
  /// have both ends silent and each of them held by the other.
  bool _due = true;

  final List<int> _in = <int>[];

  /// Where the far end said it had got to, in its own counter, or null if it
  /// has not said yet.
  int? get peerCycles => _peer;

  /// This end's counter in the far end's terms.
  int mineInPeerTerms(int mine) => mine - _offset;

  /// Whether the far end has ever reported. Until it has, this end runs
  /// ungated: a bridge with a pty or a real machine on the end of it never
  /// reports, and must not be allowed to stop the simulator dead.
  bool get heard => _peer != null;

  /// How far ahead of the far end this end is, negative when behind.
  int lead(int mine) => _peer == null ? 0 : (mine - _offset) - _peer!;

  /// Whether this end may execute the instruction at [mine] cycles.
  bool mayRun(int mine) => _peer == null || lead(mine) < leadLimit;

  /// The far end has gone. Stops gating, so a dropped link leaves a running
  /// simulator running rather than frozen.
  void forget() {
    _peer = null;
    _in.clear();
    _due = true;
    _offset = 0;
    _lastMine = null;
  }

  /// Starts again from nothing, for a link that has just been brought up.
  void reset() {
    forget();
    _reportedAt = 0;
    _due = true;
  }

  /// One turn of the clock link: takes what [arrived] on it and gives back
  /// what to send, or null if the far end's picture is still fresh enough.
  ///
  /// Both directions in one call because both of them need to know where
  /// this end has got to: what arrived has to be put into this end's terms,
  /// and what goes out is this end's own figure.
  Uint8List? exchange({required int mine, List<int> arrived = const []}) {
    // This end's counter has gone backwards, so it has been reset. The
    // offset is in terms of a counter that no longer exists.
    final last = _lastMine;
    if (last != null && mine < last && _peer != null) {
      _offset = mine - _peer!;
    }
    _lastMine = mine;
    if (arrived.isNotEmpty) _receive(arrived, mine);
    return report(mine);
  }

  /// Bytes to send saying this end is at [mine], or null if the far end's
  /// picture is still fresh enough.
  ///
  /// [force] reports regardless, which is what a link coming up wants: the
  /// far end is gating on a figure it has not got.
  Uint8List? report(int mine, {bool force = false}) {
    if (!force && !_due && (mine - _reportedAt).abs() < reportEvery) {
      return null;
    }
    _due = false;
    _reportedAt = mine;
    final out = Uint8List(recordLength);
    out[0] = magic;
    for (var i = 0; i < 8; i++) {
      out[8 - i] = (mine >> (8 * i)) & 0xFF;
    }
    return out;
  }

  /// Takes bytes that arrived on the clock link and keeps the latest figure
  /// in them, and the offset that puts [mine] in the same terms.
  ///
  /// Resynchronises on [magic] rather than trusting the stream to be aligned,
  /// so a link that was joined part-way through a record finds its feet
  /// instead of reading nonsense for ever.
  void _receive(List<int> bytes, int mine) {
    _in.addAll(bytes);
    var i = 0;
    while (true) {
      while (i < _in.length && _in[i] != magic) {
        i++;
      }
      if (_in.length - i < recordLength) break;
      var v = 0;
      for (var k = 1; k < recordLength; k++) {
        v = (v << 8) | _in[i + k];
      }
      // The first figure from the far end, or one lower than the last --
      // which is the far end having been reset. Either way the two counters
      // have to be put in step again. The offset carries the one-way
      // latency of this report with it, which is a few hundred cycles and
      // constant, so it comes out of the lead limit and not out of
      // correctness.
      if (_peer == null || v < _peer!) _offset = mine - v;
      _peer = v;
      i += recordLength;
    }
    _in.removeRange(0, i);
    // A stream that is all noise must not grow without limit.
    if (_in.length > 64) _in.removeRange(0, _in.length - 8);
  }

  /// Marks the start of a record on the clock link. Not a printable
  /// character and not H'AA or H'FF, so a misjoined or half-open link is
  /// unlikely to look like one by accident.
  static const int magic = 0xC7;

  /// A magic byte and a 64-bit cycle count, big-endian like the processor.
  ///
  /// Sixty-four bits because thirty-two is not enough: at 11.0592 MHz a
  /// counter passes 2^32 after about six and a half minutes, and a pair left
  /// stitching for an afternoon would wrap and have each end believe the
  /// other had jumped back to the beginning of time.
  static const int recordLength = 9;
}
