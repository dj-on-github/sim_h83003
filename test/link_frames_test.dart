// Multiplexing the SCI bytes and the clock records onto the bridge's socket.
//
// The property worth testing is the ordering one, because it is the whole
// reason this exists: a clock record sent after a byte has to be read after
// that byte, so that "the far end is at cycle N" implies "and I hold
// everything it sent before N".

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/link_frames.dart';
import 'package:sim_h83003/peer_clock.dart';

void main() {
  /// A framer that has already been greeted, as both ends are the moment
  /// their connection is up.
  LinkFramer joined() {
    final f = LinkFramer();
    f.accept(LinkFramer.greeting, (_) {});
    return f;
  }

  group('the greeting', () {
    test('a framer is not greeted until it has been', () {
      final f = LinkFramer();
      expect(f.greeted, isFalse);
      expect(f.hello(), LinkFramer.greeting);
      f.accept(LinkFramer.greeting, (_) {});
      expect(f.greeted, isTrue);
      expect(f.error, isNull);
    });

    test('it may arrive a byte at a time', () {
      final f = LinkFramer();
      for (final b in LinkFramer.greeting) {
        f.accept([b], (_) {});
      }
      expect(f.greeted, isTrue);
    });

    test('a far end that is not a simulator is reported, not guessed at', () {
      // What a pty, a terminal or a real machine would send: its own
      // protocol. Taken as frames it would be read as types and lengths and
      // would go wrong in a hundred places, so it is caught in one.
      final f = LinkFramer();
      f.accept([0xAA, 0x80, 0x40, 0x00], (_) {});
      expect(f.greeted, isFalse);
      expect(f.error, isNotNull);
      expect(f.error, contains('say hello'));
      // And it stays shut rather than trying to recover.
      expect(f.accept(LinkFramer.greeting, (_) {}), isEmpty);
    });

    test('a reset puts it back ready for a new connection', () {
      final f = LinkFramer();
      f.accept([1, 2, 3, 4], (_) {});
      expect(f.error, isNotNull);
      f.reset();
      expect(f.error, isNull);
      f.accept(LinkFramer.greeting, (_) {});
      expect(f.greeted, isTrue);
    });
  });

  group('carrying data', () {
    test('what goes in comes out', () {
      final tx = joined();
      final rx = joined();
      final payload = [0x30, 0x00, 0x01, 0xFF, 0x00, 0xAA, 0xC7, 0x01];
      expect(rx.accept(tx.frameData(payload), (_) {}), payload);
    });

    test('a byte that looks like a header is still just a byte', () {
      // The clock record's magic, the frame types, and H'FF -- all of them
      // ordinary data as far as this is concerned, because the length says
      // how much to take and nothing is scanned for.
      final tx = joined();
      final rx = joined();
      final nasty = [
        PeerClock.magic,
        LinkFramer.typeData,
        LinkFramer.typeClock,
        0x00,
        0xFF,
        0xFF,
      ];
      expect(rx.accept(tx.frameData(nasty), (_) {}), nasty);
    });

    test('a frame split across deliveries waits for the rest of itself', () {
      final tx = joined();
      final rx = joined();
      final framed = tx.frameData([1, 2, 3, 4, 5]);
      expect(rx.accept(framed.sublist(0, 2), (_) {}), isEmpty);
      expect(rx.accept(framed.sublist(2, 6), (_) {}), isEmpty);
      expect(rx.accept(framed.sublist(6), (_) {}), [1, 2, 3, 4, 5]);
    });

    test('a burst longer than one frame is split and rejoined', () {
      final tx = joined();
      final rx = joined();
      final big = List<int>.generate(LinkFramer.maxPayload * 2 + 7, (i) => i & 0xFF);
      final framed = tx.frameData(big);
      expect(framed.length, big.length + 3 * 4);
      expect(rx.accept(framed, (_) {}), big);
    });

    test('an empty send frames nothing', () {
      expect(joined().frameData(const []), isEmpty);
    });
  });

  group('the ordering that is the point of this', () {
    test('a record sent after a byte is read after it', () {
      final tx = joined();
      final rx = joined();
      final clock = PeerClock(reportEvery: 1);

      // The module answers, and then says where its clock has got to.
      final wire = <int>[
        ...tx.frameData([0xAA]),
        ...tx.frameClock(clock.report(50000, force: true)!),
      ];

      // The receiver gets both in one delivery, and must see the byte on
      // the way to the record rather than after it.
      final order = <String>[];
      final data = rx.accept(wire, (record) => order.add('clock'));
      expect(data, [0xAA]);
      expect(order, ['clock']);

      // The guarantee stated the other way round: there is no delivery that
      // yields the record without also yielding the byte, because the byte
      // is earlier in the stream and the parser does not skip.
      final rx2 = joined();
      for (var cut = 1; cut < wire.length; cut++) {
        final a = LinkFramer();
        a.accept(LinkFramer.greeting, (_) {});
        var sawClock = false;
        final got = <int>[];
        got.addAll(a.accept(wire.sublist(0, cut), (_) => sawClock = true));
        if (sawClock) {
          expect(got, [0xAA],
              reason: 'the record cannot arrive before the byte, whatever '
                  'the socket does with the boundaries (cut at $cut)');
        }
      }
      expect(rx2.greeted, isTrue);
    });

    test('a clock record survives the trip and gates the receiver', () {
      final tx = joined();
      final rx = joined();
      final mine = PeerClock(reportEvery: 1);
      final theirs = PeerClock(leadLimit: 2048);

      final wire = tx.frameClock(mine.report(10000, force: true)!);
      rx.accept(
          wire, (record) => theirs.exchange(mine: 10000, arrived: record));

      expect(theirs.heard, isTrue);
      expect(theirs.mayRun(10000), isTrue);
      expect(theirs.mayRun(10000 + 2048), isFalse);
    });
  });

  group('a type this end does not know', () {
    test('is stepped over rather than fatal', () {
      // The header says how long it is, so a newer far end can add a kind of
      // record without an older near end losing the stream.
      final tx = joined();
      final rx = joined();
      final wire = <int>[
        0x7F, 0x00, 0x00, 0x03, 0xDE, 0xAD, 0xBE, // something from the future
        ...tx.frameData([0x11, 0x22]),
      ];
      expect(rx.accept(wire, (_) {}), [0x11, 0x22]);
      expect(rx.error, isNull);
    });
  });
}
