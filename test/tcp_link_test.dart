// The SCI tab's TCP transport.
//
// It exists because libserialport will not open a pty: on macOS sp_list_ports
// walks the IOKit registry, which knows only real serial hardware, and
// sp_open fails on a pty even when nothing holds it -- while a plain POSIX
// open of the same device works. So the limitation is the library's, and no
// amount of typing a path into the tab would have got round it. A socket
// does, and socat joins a pty to the socket.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/sci_bridge.dart';
import 'package:sim_h83003/tcp_link.dart';

/// Waits for [check] to hold, so nothing races the event loop.
Future<bool> until(bool Function() check,
    {Duration limit = const Duration(seconds: 10)}) async {
  final end = DateTime.now().add(limit);
  while (DateTime.now().isBefore(end)) {
    if (check()) return true;
    await Future<void>.delayed(const Duration(milliseconds: 5));
  }
  return check();
}

void main() {
  group('the link on its own', () {
    test('binds a port and reports it', () async {
      final link = TcpLink();
      expect(await link.open(0, 19200), isNull, reason: '0 asks for any port');
      expect(link.isOpen, isTrue);
      expect(link.port, greaterThan(0));
      expect(link.isConnected, isFalse, reason: 'nothing has connected yet');
      await link.close();
      expect(link.isOpen, isFalse);
    });

    test('refuses a port already taken', () async {
      final first = TcpLink();
      await first.open(0, 19200);
      final second = TcpLink();
      final err = await second.open(first.port, 19200);
      expect(err, isNotNull);
      expect(second.isOpen, isFalse);
      await first.close();
      await second.close();
    });

    test('carries bytes both ways', () async {
      final link = TcpLink();
      await link.open(0, 19200);
      final client = await Socket.connect(
          InternetAddress.loopbackIPv4, link.port);
      final fromLink = <int>[];
      client.listen(fromLink.addAll);
      await until(() => link.isConnected);

      client.add([0x45, 0x42]); // "EB"
      await until(() => link.bytesIn >= 2);
      expect(link.drain(), [0x45, 0x42]);
      expect(link.drain(), isEmpty, reason: 'draining takes what it hands out');

      link.send([0x42, 0x4F, 0x53]); // "BOS"
      await until(() => fromLink.length >= 3);
      expect(fromLink, [0x42, 0x4F, 0x53]);
      expect(link.bytesOut, 3);

      await client.close();
      await link.close();
    });

    test('takes one caller at a time', () async {
      final link = TcpLink();
      await link.open(0, 19200);
      final a = await Socket.connect(InternetAddress.loopbackIPv4, link.port);
      await until(() => link.isConnected);

      final b = await Socket.connect(InternetAddress.loopbackIPv4, link.port);
      final told = <int>[];
      b.listen(told.addAll);
      await until(() => told.isNotEmpty);
      expect(String.fromCharCodes(told), contains('already has a connection'));

      await a.close();
      await b.close();
      await link.close();
    });

    test('a caller going away leaves the link listening', () async {
      final link = TcpLink();
      await link.open(0, 19200);
      final c = await Socket.connect(InternetAddress.loopbackIPv4, link.port);
      await until(() => link.isConnected);
      await c.close();
      await until(() => !link.isConnected);
      expect(link.isOpen, isTrue, reason: 'still listening for the next one');
      await link.close();
    });
  });

  group('with the machine on the other end', () {
    final dump = File('bernina_artista180/Bernina180_20260816.bin');

    test('the boot ROM announces itself and answers the handshake', () async {
      final cpu = H8Cpu();
      loadRawBinary(dump.readAsBytesSync(), 0, cpu.mem.poke);
      cpu.mem.poke(0x200000, 0x01); // no valid application: stay in the ROM
      cpu.reset();

      final link = TcpLink();
      await link.open(0, 19200);
      final client = await Socket.connect(
          InternetAddress.loopbackIPv4, link.port);
      final seen = <int>[];
      client.listen(seen.addAll);
      await until(() => link.isConnected);

      // The SCI tab's own pump, driven by hand.
      final outgoing = <int>[];
      final channel = cpu.sci1;
      channel.onTransmit = outgoing.add;

      var answered = false;
      for (var i = 0; i < 30000000; i++) {
        cpu.step();
        if (i % 20000 != 0) continue;
        pumpSciBridge(
          channel: channel,
          outgoing: outgoing,
          phiHz: 11059200,
          setBaud: link.setBaud,
          drain: link.drain,
          send: link.send,
        );
        await Future<void>.delayed(Duration.zero);
        if (!answered && String.fromCharCodes(seen).contains('BOS')) {
          client.add('EB'.codeUnits); // claim the link
          answered = true;
        }
        if (answered && seen.length > 4) break;
      }

      final text = String.fromCharCodes(seen);
      expect(text, contains('BOS'),
          reason: 'the boot ROM announces itself down the socket');
      expect(answered, isTrue);
      expect(link.bytesOut, greaterThan(0));

      await client.close();
      await link.close();
    }, skip: dump.existsSync() ? false : 'needs the machine dump');
  });

  // The dialling end exists for the embroidery-module simulator: the two
  // simulators are separate processes, one of them has to go first, and
  // whichever that is must not have to be the listener. So the thing worth
  // testing is not that a dial works -- it is that it keeps working when
  // the far end is not there yet.
  group('dialling out', () {
    test('connects to a listener and carries bytes both ways', () async {
      final server = TcpLink();
      await server.open(0, 19200);
      final dialler = TcpLink();
      expect(await dialler.connect('localhost', server.port, 19200), isNull);
      expect(dialler.isOutbound, isTrue);
      expect(dialler.host, 'localhost');
      expect(dialler.isOpen, isTrue,
          reason: 'open, even though it binds nothing');

      expect(await until(() => dialler.isConnected && server.isConnected),
          isTrue);

      dialler.send([1, 2, 3]);
      // drain() empties, so collect across pumps rather than in one go.
      final atServer = <int>[];
      expect(
          await until(() {
            atServer.addAll(server.drain());
            return atServer.length >= 3;
          }),
          isTrue);
      expect(atServer, [1, 2, 3]);

      server.send([4, 5]);
      final atDialler = <int>[];
      expect(
          await until(() {
            atDialler.addAll(dialler.drain());
            return atDialler.length >= 2;
          }),
          isTrue);
      expect(atDialler, [4, 5]);

      await dialler.close();
      await server.close();
    });

    test('retries until the other end appears, whichever starts first',
        () async {
      // A port nothing is listening on. Found by binding one and letting it
      // go, which is the only way to name a free port without guessing.
      final probe = await ServerSocket.bind(InternetAddress.loopbackIPv4, 0);
      final port = probe.port;
      await probe.close();

      final dialler = TcpLink();
      dialler.retryInterval = const Duration(milliseconds: 50);
      expect(await dialler.connect('localhost', port, 19200), isNull,
          reason: 'nothing to connect to is not an error here');
      expect(dialler.isConnected, isFalse);
      // It has tried and failed at least once by now, and said so.
      expect(await until(() => dialler.lastError != null), isTrue);

      // Now the other simulator starts.
      final server = TcpLink();
      expect(await server.open(port, 19200), isNull);
      expect(await until(() => dialler.isConnected && server.isConnected),
          isTrue);
      expect(dialler.lastError, isNull, reason: 'the failures are behind it');

      await dialler.close();
      await server.close();
    });

    test('closing stops it dialling', () async {
      final probe = await ServerSocket.bind(InternetAddress.loopbackIPv4, 0);
      final port = probe.port;
      await probe.close();

      final dialler = TcpLink();
      dialler.retryInterval = const Duration(milliseconds: 20);
      await dialler.connect('localhost', port, 19200);
      expect(await until(() => dialler.lastError != null), isTrue);
      await dialler.close();
      expect(dialler.isOpen, isFalse);
      expect(dialler.isOutbound, isFalse);

      // A listener appearing afterwards must not be connected to: the user
      // switched the link off, and a retry timer still running would bring
      // it back up behind their back.
      final server = TcpLink();
      await server.open(port, 19200);
      await Future<void>.delayed(const Duration(milliseconds: 150));
      expect(server.isConnected, isFalse);
      expect(dialler.isConnected, isFalse);
      await server.close();
    });

    test('a dropped connection is re-dialled', () async {
      final server = TcpLink();
      await server.open(0, 19200);
      final dialler = TcpLink();
      dialler.retryInterval = const Duration(milliseconds: 30);
      await dialler.connect('localhost', server.port, 19200);
      expect(await until(() => dialler.isConnected), isTrue);

      // The other simulator is restarted: its socket goes, and comes back
      // on the same port.
      await server.close();
      expect(await until(() => !dialler.isConnected), isTrue);
      final again = TcpLink();
      await again.open(server.port, 19200);
      expect(await until(() => dialler.isConnected && again.isConnected),
          isTrue,
          reason: 'the dialler found it again without being told');

      await dialler.close();
      await again.close();
    });
  });
}
