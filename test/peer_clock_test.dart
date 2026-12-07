// The clock agreement between two bridged simulators.
//
// What is being tested is mostly the gate's behaviour at its edges, because
// those are where it does harm if it is wrong: a gate that never releases
// freezes a simulator whose partner has gone away, and a gate that never
// holds puts the drift back.

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/peer_clock.dart';

/// Hands everything [from] has to say to [to], as a socket would.
void carry(PeerClock from, PeerClock to, int fromCycles, int toCycles) {
  final out = from.report(fromCycles, force: true);
  if (out != null) to.exchange(mine: toCycles, arrived: out);
}

void main() {
  group('an end that has not heard from its peer is not held back', () {
    test('a fresh clock gates nothing', () {
      final c = PeerClock();
      expect(c.heard, isFalse);
      expect(c.mayRun(0), isTrue);
      expect(c.mayRun(1 << 40), isTrue,
          reason: 'a bridge with a pty or a real machine on it never reports, '
              'and must not stop the simulator dead');
      expect(c.lead(12345), 0);
    });

    test('a peer that goes away releases the gate', () {
      final c = PeerClock(leadLimit: 100);
      c.exchange(mine: 0, arrived: PeerClock().report(0, force: true)!);
      expect(c.heard, isTrue);
      expect(c.mayRun(500), isFalse);
      c.forget();
      expect(c.heard, isFalse);
      expect(c.mayRun(500), isTrue);
    });
  });

  group('the gate holds the faster end to the slower one', () {
    test('level is allowed, a lead limit away is not', () {
      final fast = PeerClock(leadLimit: 2048);
      carry(PeerClock(), fast, 10000, 10000);
      expect(fast.mayRun(10000), isTrue);
      expect(fast.mayRun(12047), isTrue);
      expect(fast.mayRun(12048), isFalse);
      expect(fast.lead(12048), 2048);
    });

    test('an end that is behind is never held', () {
      final slow = PeerClock(leadLimit: 2048);
      carry(PeerClock(), slow, 3000, 1000);
      // Datumed at 1000 against 3000, so being 2000 adrift of the far end's
      // counter is not being behind -- it is where this end started. What is
      // behind is ground lost since then.
      expect(slow.mayRun(1000), isTrue);
      expect(slow.lead(1000), 0);
      expect(slow.lead(500), -500);
      expect(slow.mayRun(500), isTrue);
    });

    test('a head start is datumed away rather than counted as a lead', () {
      // The two counters have nothing to do with each other: each starts at
      // nought when its own processor was reset, and the two simulators are
      // started by hand minutes apart. Gating on the raw figures held the
      // end that was started first still for as long as it had been
      // running, which is indistinguishable from a hang.
      final old = PeerClock(leadLimit: 2048);
      const minutesOfRunning = 33000000;
      carry(PeerClock(), old, 0, minutesOfRunning);
      expect(old.lead(minutesOfRunning), 0);
      expect(old.mayRun(minutesOfRunning), isTrue,
          reason: 'it has not gained a thing on the far end; it was simply '
              'switched on first');
      expect(old.mayRun(minutesOfRunning + 4096), isFalse,
          reason: 'but ground gained after they met still counts');
    });

    test('a Reset in either window re-datums instead of deadlocking', () {
      final a = PeerClock(leadLimit: 2048);
      // In step at a million each.
      carry(PeerClock(), a, 1000000, 1000000);
      expect(a.lead(1000000), 0);

      // The far end is reset: its counter restarts at nought. Taken at face
      // value this end is suddenly a million cycles ahead and would wait
      // for ever for a counter that will not get there for a tenth of a
      // second -- or, after a longer run, for minutes.
      carry(PeerClock(), a, 0, 1000000);
      expect(a.lead(1000000), 0);
      expect(a.mayRun(1000000), isTrue);

      // This end is reset instead: its own counter goes backwards.
      final b = PeerClock(leadLimit: 2048);
      carry(PeerClock(), b, 1000000, 1000000);
      b.exchange(mine: 0);
      expect(b.lead(0), 0);
      expect(b.mayRun(0), isTrue);
    });

    test('two ends at wildly different host speeds stay together', () {
      // The measured mismatch: the module got through 521,820 cycles in the
      // budget where the machine managed 407,277. Run them against each
      // other with the gate in the middle and see how far apart they get.
      const limit = 2048;
      final a = PeerClock(leadLimit: limit, reportEvery: limit ~/ 4);
      final b = PeerClock(leadLimit: limit, reportEvery: limit ~/ 4);
      var ac = 0;
      var bc = 0;
      var worst = 0;
      for (var turn = 0; turn < 20000; turn++) {
        // Each turn is a slice of host work; a runs 28% faster than b.
        if (a.mayRun(ac)) ac += 128;
        if (b.mayRun(bc)) bc += 100;
        final out = a.exchange(mine: ac);
        if (out != null) b.exchange(mine: bc, arrived: out);
        final back = b.exchange(mine: bc);
        if (back != null) a.exchange(mine: ac, arrived: back);
        final apart = (ac - bc).abs();
        if (apart > worst) worst = apart;
      }
      expect(worst, lessThanOrEqualTo(limit + 128),
          reason: 'never more than the limit apart, plus the slice that '
              'carried it over');
      expect(ac, greaterThan(1000000),
          reason: 'and they still get somewhere: the pair runs at the speed '
              'of its slower half, not at nothing');
      expect((ac - bc).abs(), lessThan(limit * 2));
    });
  });

  group('the wire format', () {
    test('a report is a magic byte and eight big-endian ones', () {
      final c = PeerClock();
      final r = c.report(0x0102030405060708, force: true)!;
      expect(r.length, PeerClock.recordLength);
      expect(r[0], PeerClock.magic);
      expect(r.sublist(1), [1, 2, 3, 4, 5, 6, 7, 8]);
    });

    test('a count past 2^32 survives the trip', () {
      // Six and a half minutes at 11.0592 MHz, so not a corner case: a pair
      // left stitching for an afternoon would wrap a 32-bit field and have
      // each end believe the other had jumped back to the beginning.
      const big = 0x1_0000_1234;
      final a = PeerClock();
      final b = PeerClock();
      carry(a, b, big, 0);
      expect(b.peerCycles, big);
    });

    test('reports come no more often than asked for', () {
      final c = PeerClock(reportEvery: 500);
      expect(c.report(0, force: true), isNotNull);
      expect(c.report(499), isNull);
      expect(c.report(500), isNotNull);
      expect(c.report(999), isNull);
      expect(c.report(1000), isNotNull);
    });

    test('a reset clock reports again straight away', () {
      final c = PeerClock(reportEvery: 500);
      expect(c.report(0, force: true), isNotNull);
      expect(c.report(100), isNull);
      c.reset();
      expect(c.report(100), isNotNull,
          reason: 'a link that has just come up has a peer gating on a '
              'figure it has not got');
    });
  });

  group('a stream joined part-way through finds its feet', () {
    test('rubbish before a record is skipped', () {
      final c = PeerClock();
      final good = PeerClock().report(777, force: true)!;
      c.exchange(mine: 0, arrived: [1, 2, 3, 0xAA, 0xFF, ...good]);
      expect(c.peerCycles, 777);
    });

    test('a record split across two deliveries is still read', () {
      final c = PeerClock();
      final good = PeerClock().report(4242, force: true)!;
      c.exchange(mine: 0, arrived: good.sublist(0, 4));
      expect(c.heard, isFalse);
      c.exchange(mine: 0, arrived: good.sublist(4));
      expect(c.peerCycles, 4242);
    });

    test('the latest of several records in one delivery wins', () {
      final c = PeerClock();
      final a = PeerClock().report(1, force: true)!;
      final b = PeerClock().report(2, force: true)!;
      final d = PeerClock().report(3, force: true)!;
      c.exchange(mine: 0, arrived: [...a, ...b, ...d]);
      expect(c.peerCycles, 3);
    });

    test('a stream of pure noise does not grow without limit', () {
      final c = PeerClock();
      for (var i = 0; i < 100; i++) {
        c.exchange(mine: 0, arrived: List<int>.filled(64, 0x00));
      }
      expect(c.heard, isFalse);
      // And a real record after all that noise is still found.
      c.exchange(mine: 0, arrived: PeerClock().report(55, force: true)!);
      expect(c.peerCycles, 55);
    });
  });
}
