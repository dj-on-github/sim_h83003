// A TCP socket standing in for a host serial port.
//
// libserialport is the only way the SCI tab could reach the outside world,
// and on macOS it will not open a pty: sp_list_ports walks the IOKit
// registry, which knows only real serial hardware, and sp_open fails on a
// pty even when nothing else holds it. Plain POSIX open on the same device
// is fine, so the limitation is the library's rather than the system's --
// which means no amount of letting the user type a path would have helped.
//
// A socket sidesteps it entirely. This listens, and socat joins a pty to it:
//
//     socat pty,raw,echo=0,link=/tmp/artista TCP:localhost:5555
//
// after which /tmp/artista behaves like a machine on a wire, and anything
// that opens a serial port -- the burner, a terminal -- can talk to it.
//
// One connection at a time. A second caller is closed straight away rather
// than queued, because two hosts on one SCI channel is not a thing the
// machine could do.

import 'dart:async';
import 'dart:io';
import 'dart:typed_data';

class TcpLink {
  ServerSocket? _server;
  Socket? _client;
  StreamSubscription<Uint8List>? _sub;

  final List<int> _received = [];
  int _port = 0;
  int _baud = 0;
  int _bytesIn = 0;
  int _bytesOut = 0;
  String? _lastError;
  bool _connected = false;

  // ---- dialling out ----------------------------------------------------
  //
  // Listening is enough for a host on the other end -- socat, a terminal,
  // the burner -- because a host can be told to connect. Two simulators are
  // a different shape: joining the sewing machine's SCI0 to the embroidery
  // module's needs one of them to dial, and neither is more naturally the
  // host than the other. So this listens OR connects, and the module's
  // simulator connects.
  //
  // Which also settles the start-up order, which otherwise there would be
  // one of: the dialler retries until the listener is there, so either
  // simulator can be started first and the link comes up when the second
  // one does. Without that the module would have to be launched second,
  // every time, and a stale connection would stay dead until someone
  // noticed.
  String? _host;
  bool _outbound = false;
  Timer? _retry;
  bool _closing = false;

  /// How long between attempts to reach a listener that is not there yet,
  /// and the timeout on each attempt.
  ///
  /// Per link rather than a constant, because a second is the right wait
  /// for a person starting the other simulator by hand and far too long for
  /// a test, which would otherwise spend a second of wall clock proving
  /// that a retry happens at all.
  Duration retryInterval = const Duration(seconds: 1);

  /// True when the link is in use: listening, or dialling out whether or not
  /// the far end has answered yet.
  bool get isOpen => _server != null || _outbound;

  /// True when this end dials out rather than listens.
  bool get isOutbound => _outbound;

  /// The far end, when dialling out.
  String? get host => _host;

  /// True once something has actually connected. The bridge is useful before
  /// this -- the machine can run with nothing listening, exactly as it would
  /// with an unplugged cable -- so it is reported rather than waited for.
  bool get isConnected => _connected;

  int get port => _port;
  int get baud => _baud;
  int get bytesIn => _bytesIn;
  int get bytesOut => _bytesOut;
  String? get lastError => _lastError;

  String describe() {
    if (_outbound) {
      final where = '${_host ?? 'localhost'}:$_port';
      return _connected ? '$where, connected' : '$where, dialling';
    }
    return _connected
        ? 'port $_port, connected'
        : 'port $_port, waiting for a connection';
  }

  /// Starts listening on [port]. Returns null on success, or why it failed.
  Future<String?> open(int port, int baud) async {
    await close();
    _lastError = null;
    _baud = baud;
    _bytesIn = 0;
    _bytesOut = 0;
    try {
      // Loopback only. This hands out control of the simulated machine, so
      // it has no business being reachable from the network.
      final s = await ServerSocket.bind(InternetAddress.loopbackIPv4, port);
      _server = s;
      _port = s.port;
      s.listen(_accept, onError: (Object e) => _lastError = '$e');
      return null;
    } catch (e) {
      await close();
      return _lastError = '$e';
    }
  }

  /// Dials [host]:[port] instead of listening, and keeps dialling.
  ///
  /// Returns null straight away: there is nothing to report yet, because a
  /// listener that is not up is the normal case rather than a failure. Watch
  /// [isConnected] and [lastError] for what happened. [close] stops it.
  Future<String?> connect(String host, int port, int baud) async {
    await close();
    _closing = false;
    _lastError = null;
    _baud = baud;
    _bytesIn = 0;
    _bytesOut = 0;
    _host = host;
    _port = port;
    _outbound = true;
    _dial();
    return null;
  }

  Future<void> _dial() async {
    if (_closing || !_outbound || _client != null) return;
    try {
      final s = await Socket.connect(_host ?? 'localhost', _port,
          timeout: retryInterval);
      if (_closing || !_outbound) {
        s.destroy();
        return;
      }
      _lastError = null;
      _adopt(s);
    } catch (e) {
      // Expected until the other simulator is listening, so it is recorded
      // and retried rather than surfaced as a hard error.
      _lastError = '$e';
      _scheduleDial();
    }
  }

  void _scheduleDial() {
    if (_closing || !_outbound) return;
    _retry?.cancel();
    _retry = Timer(retryInterval, _dial);
  }

  void _accept(Socket socket) {
    if (_client != null) {
      // Already busy: say so on the wire rather than leaving them wondering.
      socket.write('the simulator already has a connection\r\n');
      socket.destroy();
      return;
    }
    _adopt(socket);
  }

  /// Called the moment a connection comes up, before anything is read from
  /// it, so that a caller with something to say first can say it first.
  ///
  /// The embroidery link's framing needs this. Its greeting has to be the
  /// first thing on the wire or the far end reads a frame header as one, and
  /// "when the bridge was switched on" is not that moment: a dialling link
  /// is switched on long before anything answers, and a link that drops and
  /// comes back needs to say it again.
  void Function()? onConnected;

  /// Takes a connected socket, however it was got, and starts reading it.
  void _adopt(Socket socket) {
    // Nagle would hold a single byte back waiting for company, and a byte at
    // a time with an answer expected is exactly this protocol's shape.
    socket.setOption(SocketOption.tcpNoDelay, true);
    _client = socket;
    _connected = true;
    _sub = socket.listen(
      (data) {
        _received.addAll(data);
        _bytesIn += data.length;
      },
      onError: (Object e) {
        _lastError = '$e';
        _dropClient();
      },
      onDone: _dropClient,
      cancelOnError: false,
    );
    // After the reader is attached, so nothing that arrives in answer can be
    // missed, and before the caller's own run loop gets a turn.
    onConnected?.call();
  }

  void _dropClient() {
    _sub?.cancel();
    _sub = null;
    _client?.destroy();
    _client = null;
    _connected = false;
    // A listener waits for the next caller; a dialler has to call again, or
    // restarting the other simulator would leave this one silently unplugged.
    if (_outbound) _scheduleDial();
  }

  /// The simulated channel's rate, recorded so the tab can show it.
  ///
  /// Nothing is done with it. A socket has no bit rate, so the 'J' command's
  /// change of speed part-way through a download -- which a real port has to
  /// follow or the link turns to noise -- costs nothing here.
  void setBaud(int rate) {
    if (rate > 0) _baud = rate;
  }

  void send(List<int> data) {
    final c = _client;
    if (c == null || data.isEmpty) return;
    try {
      c.add(data);
      _bytesOut += data.length;
    } catch (e) {
      _lastError = '$e';
      _dropClient();
    }
  }

  /// Hands over everything that has arrived since the last call.
  List<int> drain() {
    if (_received.isEmpty) return const [];
    final out = List<int>.from(_received);
    _received.clear();
    return out;
  }

  Future<void> close() async {
    // Set before dropping the client, because _dropClient would otherwise
    // schedule another dial on the way out of the close.
    _closing = true;
    _outbound = false;
    _retry?.cancel();
    _retry = null;
    _host = null;
    _dropClient();
    final s = _server;
    _server = null;
    _received.clear();
    if (s != null) {
      try {
        await s.close();
      } catch (_) {
        // Already gone; nothing to report.
      }
    }
  }
}
