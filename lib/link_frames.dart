// Carrying the SCI bytes and the clock records down one socket.
//
// WHY ONE SOCKET AND NOT TWO
//
// The clock agreement in peer_clock.dart bounds how far apart the two
// simulators' cycle counters may get. On its own that is not enough, and the
// first version of this -- a second socket beside the bridge, carrying
// nothing but cycle counts -- showed it. Under a host busy enough to matter,
// an embroidery run still lost about one step request in forty, where the
// same pair on an idle host lost none.
//
// Two TCP connections have no order between them. The agreement says that
// when this end hears the far end is at cycle N, this end will not run past
// N plus a couple of thousand; it says nothing about where the far end's
// *bytes* are. A reply byte can be sitting in the data socket, undelivered,
// while a clock record from after it has already arrived on the other
// socket, and this end -- satisfied that the two clocks are in step -- runs
// its timeout out and concludes the module never answered.
//
// One socket fixes it for nothing, because TCP will not reorder a stream.
// A clock record sent after a byte arrives after that byte, so the
// agreement's guarantee becomes the one that was wanted:
//
//   when this end sees the far end at cycle N, it already holds every byte
//   the far end sent before N -- and it will not run more than the lead
//   limit past N.
//
// Which bounds, in the receiver's own cycles, how late a byte can be. That
// is the quantity the firmware's timeouts are measured in, so that is the
// one worth bounding.
//
// WHAT IT COSTS
//
// Four bytes of header on each burst, and a protocol on a link that was a
// bare byte stream. The bare stream is the thing that lets the same bridge
// serve a pty, socat, the burner or a real machine, so this is only switched
// on when the user has said the far end is another simulator -- and if it is
// not, the greeting below arrives there as four bytes of rubbish and the
// link is wrong in a way that says so, rather than quietly.

import 'dart:typed_data';

/// One end of the multiplexed link.
class LinkFramer {
  /// Sent first by both ends and required first from both ends.
  ///
  /// Not a negotiation -- there is nothing to negotiate, because both ends
  /// are the same program. It is a check: a far end that is not a simulator
  /// with this switched on fails it immediately and in one place, instead of
  /// framing a firmware protocol's bytes as lengths and types and producing
  /// a hundred different symptoms.
  static const List<int> greeting = [0x48, 0x38, 0x4C, 0x31]; // 'H8L1'

  /// A burst of bytes the SCI shifted out.
  static const int typeData = 0x00;

  /// Where this end's cycle counter has got to; the payload is a
  /// [PeerClock] record.
  static const int typeClock = 0x01;

  /// The most a single frame carries. Bursts longer than this are split,
  /// which costs four more bytes and changes nothing else.
  static const int maxPayload = 0xFFFF;

  final List<int> _in = <int>[];
  var _greeted = false;
  String? _error;

  /// Whether the far end has said hello properly.
  bool get greeted => _greeted;

  /// Why the stream was abandoned, if it was.
  String? get error => _error;

  /// Forgets everything, for a link that is being brought up again.
  void reset() {
    _in.clear();
    _greeted = false;
    _error = null;
  }

  /// What to send the moment the socket is up.
  Uint8List hello() => Uint8List.fromList(greeting);

  /// [bytes] as one or more data frames.
  Uint8List frameData(List<int> bytes) => _frame(typeData, bytes);

  /// A clock record as a frame.
  Uint8List frameClock(List<int> record) => _frame(typeClock, record);

  Uint8List _frame(int type, List<int> payload) {
    final out = <int>[];
    for (var at = 0; at < payload.length; at += maxPayload) {
      final end = (at + maxPayload < payload.length) ? at + maxPayload : payload.length;
      final n = end - at;
      out
        ..add(type)
        ..add(0) // reserved, so a future type can carry a flag without a new
        //         header length
        ..add((n >> 8) & 0xFF)
        ..add(n & 0xFF)
        ..addAll(payload.getRange(at, end));
    }
    return Uint8List.fromList(out);
  }

  /// Takes what arrived and returns the SCI bytes in it, handing every clock
  /// record to [onClock] in the order it appeared.
  ///
  /// Order is the whole point: a caller that applies the data this returns
  /// and the records it was handed in that order has the guarantee described
  /// at the top of this file.
  List<int> accept(List<int> arrived, void Function(List<int> record) onClock) {
    if (_error != null) return const [];
    _in.addAll(arrived);

    if (!_greeted) {
      if (_in.length < greeting.length) return const [];
      for (var i = 0; i < greeting.length; i++) {
        if (_in[i] != greeting[i]) {
          _error = 'The far end did not say hello: expected '
              '${greeting.map((b) => b.toRadixString(16)).join(" ")} and got '
              '${_in.take(greeting.length).map((b) => b.toRadixString(16)).join(" ")}. '
              'Hold clocks needs another simulator with it switched on at the '
              'other end, not a pty, a terminal or a real machine.';
          _in.clear();
          return const [];
        }
      }
      _in.removeRange(0, greeting.length);
      _greeted = true;
    }

    final data = <int>[];
    while (_in.length >= 4) {
      final type = _in[0];
      final n = (_in[2] << 8) | _in[3];
      if (_in.length < 4 + n) break; // the rest is still on its way
      final payload = _in.sublist(4, 4 + n);
      _in.removeRange(0, 4 + n);
      switch (type) {
        case typeData:
          data.addAll(payload);
        case typeClock:
          onClock(payload);
        default:
          // A type this end does not know. Skipped rather than fatal: the
          // header says how long it is, so the stream stays readable, and a
          // newer far end can add one without breaking an older near end.
          break;
      }
    }
    return data;
  }
}
