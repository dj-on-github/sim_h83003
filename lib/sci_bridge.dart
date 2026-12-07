// Joining one simulated SCI channel to a serial port on the host.
//
// The byte movement and the rate tracking live here rather than in the UI,
// so that both the SCI tab and the command-line bridge run the same code and
// so that it can be tested without a serial port: everything that touches
// real hardware is passed in as a callback.

import 'dart:async';

import 'emb_relay.dart';
import 'sci.dart';

/// The bit rate [channel] is currently programmed to, at a system clock of
/// [phiHz], rounded to whole baud. Zero when the divisors do not describe a
/// usable rate — which is what they look like before the firmware has set
/// the channel up.
int sciBaudAt(SciChannel channel, int phiHz) {
  if (phiHz <= 0) return 0;
  final b = channel.baudAt(phiHz.toDouble());
  return (b.isFinite && b > 0) ? b.round() : 0;
}

/// The clock a run loop should pace itself to, in Hz, or 0 to run flat out.
///
/// [chosenHz] is what the user picked, and it always wins. The rule this
/// adds is the default when they picked "Max" and the channel is bridged to
/// another simulator over a socket, where Max is not a speed so much as the
/// absence of one: the CPU gets through as many cycles as the host manages
/// inside the frame's budget, which depends on what the firmware is doing.
///
/// Fine for one simulator, wrong for two. Each end measures its timeouts in
/// its own cycles and neither end's cycles are tied to anything both can
/// see. Measured over three hundred 10ms budgets of the artista pair, the
/// embroidery module got through a mean of 521,820 cycles where the machine
/// managed 407,277 -- a clock running 28% ahead -- and each end varied by
/// nearly a factor of two between one budget and the next as the firmware
/// moved between polling loops, screen work and flash.
///
/// The module restarts a 524,288-cycle byte timeout on every byte received,
/// and bytes cross at pump boundaries, so a frame split across one leaves a
/// gap of up to two budgets: about 221,000 cycles paced to phi, and over
/// 700,000 at Max. Past the timeout the module discards the part-received
/// frame, and a bulk transfer dies half-finished -- letters drawn in part,
/// selector boxes empty, or a version string declared a mismatch -- and
/// differently every run, because what breaks is where the boundaries fall.
///
/// Only for a socket. A host serial port's far end is already in real time,
/// so the same argument says pace it too; it would also make the download
/// protocol three and a half times slower, which is a trade to make
/// deliberately rather than as a side effect of this.
///
/// [clockHeld] withdraws the whole rule, and is the better answer where it
/// is available. Pacing to phi was always a way of making two clocks agree
/// by making each of them agree with a third, and it only works on a host
/// that can actually deliver phi to both windows at once. A host that cannot
/// does not report that it cannot: the end that falls short just runs slow,
/// the two clocks drift apart, and the link fails. When the two ends are
/// holding each other's clocks directly -- see PeerClock -- there is nothing
/// left for the wall clock to do, and asking for a rate the host cannot meet
/// would only add jitter to a pair that no longer needs real time at all. A
/// rate the user has chosen still wins, because a deliberately slowed
/// simulator is a thing people want.
int pacedRunHz({
  required int chosenHz,
  required bool bridgedToSocket,
  required int phiHz,
  bool clockHeld = false,
}) {
  if (chosenHz != 0) return chosenHz;
  if (clockHeld) return 0;
  if (!bridgedToSocket) return 0;
  return phiHz > 0 ? phiHz : 0;
}

/// How many cycles a run loop may let pass between calls to
/// [pumpSciBridge], or 0 when nothing is bridged and there is nothing to
/// move.
///
/// Half a character, so no byte waits longer than the line itself would
/// have taken to carry it.
///
/// The frame is the wrong unit, and that is the whole point of this. A
/// 16ms frame paced to phi is about 177,000 cycles, and the firmware's own
/// timeouts are shorter than that: state H'0D of the artista's module state
/// machine sends the module a request for the next stitch and then waits in
/// H'2351F4 for about 88,000 cycles before concluding the hoop has lost its
/// home. Pumped at the frame's edges, that window opens and shuts without a
/// byte having moved, the machine decides the module is not answering, and
/// the run stops a few stitches in -- every time, not sometimes.
///
/// This is an interval between *yields*, not merely between calls. Calling
/// this a pump interval and leaving the run loop synchronous moves nothing
/// at all over a socket, which was the first version of this and was worth
/// nothing: a Dart socket hands over what arrived, and puts what is sent on
/// the wire, when the event loop turns, and a run loop that spends ten
/// milliseconds inside one timer callback never lets it turn. Measured on a
/// pair of loopback sockets, a synchronous ten-millisecond stretch calling
/// drain and send 123,689 times moved nought bytes in either direction; the
/// same stretch yielding between calls moved them in three turns of the
/// loop, and a turn costs about 8us. So the caller must await something
/// between pumps, and this is how often.
///
/// [channel] is asked rather than told because the rate is not fixed: the
/// download protocol changes it mid-conversation, and a divisor that has
/// not been written yet reads as no rate at all, which is what the floor
/// is for.
int bridgePumpStates({required SciChannel channel, required bool bridged}) {
  if (!bridged) return 0;
  final perChar = channel.statesPerChar;
  return perChar > 1 ? perChar ~/ 2 : 256;
}

/// Moves bytes in both directions between [channel] and a host port, and
/// keeps the port's rate matching the channel's.
///
/// [outgoing] is where the channel's transmit hook has been collecting
/// bytes; it is emptied here. Bytes read from the port are handed to the
/// channel's receiver, which delivers them at the modelled line rate rather
/// than all at once, so the firmware's own polling still governs the pace.
///
/// The rate is re-applied every call because the download protocol changes
/// it mid-conversation: the host has already followed the machine to the new
/// rate, so the port has to follow too or what arrives is noise. [setBaud]
/// is expected to ignore a rate it is already at.
void pumpSciBridge({
  required SciChannel channel,
  required List<int> outgoing,
  required int phiHz,
  required void Function(int baud) setBaud,
  required List<int> Function() drain,
  required void Function(List<int> data) send,
  void Function(List<int> data)? receive,
}) {
  final baud = sciBaudAt(channel, phiHz);
  if (baud > 0) setBaud(baud);

  final incoming = drain();
  if (incoming.isNotEmpty) (receive ?? channel.receive)(incoming);

  if (outgoing.isNotEmpty) {
    send(List<int>.from(outgoing));
    outgoing.clear();
  }
}


/// An [EmbLink] over a simulated SCI channel.
///
/// Writing queues bytes into the channel's receiver, which delivers them at
/// the rate the firmware has programmed rather than all at once; reading
/// picks them off the transmitter as they are shifted out. The relay's awaits
/// are satisfied as the CPU runs, so this needs no pumping of its own — but
/// it does need the CPU to be running, and a paused machine will simply time
/// the relay out.
class SciEmbLink implements EmbLink {
  SciEmbLink(SciChannel channel, {this.receive}) : _channel = channel {
    bind(channel);
  }

  SciChannel _channel;
  SciChannel get channel => _channel;
  final void Function(List<int> data)? receive;
  final StreamController<int> _out = StreamController<int>.broadcast();

  void bind(SciChannel channel) {
    if (_channel.onTransmit == _out.add) _channel.onTransmit = null;
    _channel = channel;
    channel.onTransmit = _out.add;
  }

  @override
  void write(List<int> data) => (receive ?? channel.receive)(data);

  @override
  Stream<int> get received => _out.stream;

  /// Detaches from the channel. The transmit hook is only cleared if it is
  /// still ours, so a link that has already been replaced does not unhook
  /// whatever replaced it.
  void dispose() {
    if (channel.onTransmit == _out.add) channel.onTransmit = null;
    _out.close();
  }
}
