// No sockets: the web build. Every method is a no-op and the bridge cannot
// be switched on, the same way the serial stub behaves.

class TcpLink {
  bool get isOpen => false;
  bool get isConnected => false;
  bool get isOutbound => false;
  String? get host => null;
  int get port => 0;
  int get baud => 0;
  int get bytesIn => 0;
  int get bytesOut => 0;
  String? get lastError => 'sockets are not available on this platform';
  String describe() => 'unavailable';

  /// Here for API parity with the dart:io link; nothing dials on web.
  Duration retryInterval = const Duration(seconds: 1);

  /// Here for API parity too; nothing ever connects, so it never fires.
  void Function()? onConnected;

  Future<String?> open(int port, int baud) async => lastError;
  Future<String?> connect(String host, int port, int baud) async => lastError;
  void setBaud(int baud) {}
  void send(List<int> data) {}
  List<int> drain() => const [];
  Future<void> close() async {}
}
