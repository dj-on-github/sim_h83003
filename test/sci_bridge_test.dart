// Joining a simulated SCI channel to a host serial port.
//
// The part that touches real hardware is a thin FFI wrapper and cannot run
// without a port attached; everything above it — the rate the channel is
// programmed to, and the movement of bytes in both directions — is here,
// driven against a loopback stand-in for the port.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/sci.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/sci_bridge.dart';

/// Stands in for the host port: remembers the rates it was set to and the
/// bytes written, and hands back whatever has been queued for it.
class FakePort {
  final List<int> baudHistory = [];
  final List<int> written = [];
  final List<int> pending = [];
  int baud = 0;

  void setBaud(int b) {
    if (b == baud) return; // a real port ignores a rate it is already at
    baud = b;
    baudHistory.add(b);
  }

  List<int> drain() {
    final out = List<int>.from(pending);
    pending.clear();
    return out;
  }

  void send(List<int> data) => written.addAll(data);
}

/// Runs the channel forward, pumping the bridge the way a frame timer does.
void run(H8Cpu cpu, SciChannel ch, FakePort port, List<int> out, int steps,
    {int phiHz = 11059200}) {
  for (var i = 0; i < steps; i++) {
    cpu.step();
    if (i % 500 == 0) {
      pumpSciBridge(
        channel: ch,
        outgoing: out,
        phiHz: phiHz,
        setBaud: port.setBaud,
        drain: port.drain,
        send: port.send,
      );
    }
  }
  pumpSciBridge(
    channel: ch,
    outgoing: out,
    phiHz: phiHz,
    setBaud: port.setBaud,
    drain: port.drain,
    send: port.send,
  );
}

void main() {
  test('host receive routing targets the worker rather than the display model', () {
    final cpu = H8Cpu();
    final port = FakePort()..pending.addAll([0x55, 0xAA]);
    final received = <int>[];
    pumpSciBridge(
      channel: cpu.sci0,
      outgoing: [],
      phiHz: 11059200,
      setBaud: port.setBaud,
      drain: port.drain,
      send: port.send,
      receive: received.addAll,
    );
    expect(received, [0x55, 0xAA]);
    expect(cpu.sci0.rxQueue, isEmpty);
  });

  test('relay remains connected when ownership returns a new SCI model', () async {
    final cpu = H8Cpu();
    final received = <int>[];
    final link = SciEmbLink(cpu.sci0, receive: received.addAll);
    final transmitted = <int>[];
    final subscription = link.received.listen(transmitted.add);
    link.write([1, 2]);
    link.bind(cpu.sci1);
    link.write([4]);
    expect(cpu.sci0.onTransmit, isNull);
    cpu.sci1.onTransmit!(3);
    await Future<void>.delayed(Duration.zero);
    expect(received, [1, 2, 4]);
    expect(transmitted, [3]);
    expect(cpu.sci1.rxQueue, isEmpty);
    void otherOwner(int byte) {}
    cpu.sci1.onTransmit = otherOwner;
    link.bind(cpu.sci0);
    expect(cpu.sci1.onTransmit, otherOwner);
    await subscription.cancel();
    link.dispose();
    expect(cpu.sci0.onTransmit, isNull);
  });

  test('the real download protocol runs over the bridge', () {
    final dump = File('bernina_artista180/Bernina180_20260816.bin');
    if (!dump.existsSync()) {
      markTestSkipped('memory dump not present');
      return;
    }

    final cpu = H8Cpu();
    loadRawBinary(dump.readAsBytesSync(), 0, cpu.mem.poke);
    cpu.mem.poke(0x200000, 0x01); // keep the boot ROM in charge of the link
    cpu.reset();

    final ch = cpu.sci[1];
    final port = FakePort();
    final out = <int>[];
    ch.onTransmit = out.add;

    void pump() => pumpSciBridge(
          channel: ch,
          outgoing: out,
          phiHz: 11059200,
          setBaud: port.setBaud,
          drain: port.drain,
          send: port.send,
        );

    // Boot, then ask who it is. Nothing here touches the SCI directly: the
    // question goes in through the port and the answer comes back out of it.
    for (var i = 0; i < 1500000; i++) {
      cpu.step();
      if (i % 1000 == 0) pump();
    }
    port.written.clear();
    port.pending.addAll('I'.codeUnits);
    for (var i = 0; i < 2000000; i++) {
      cpu.step();
      if (i % 1000 == 0) pump();
    }
    pump();

    expect(String.fromCharCodes(port.written), contains('BERNINA'));
    expect(port.baud, 19200, reason: 'the rate the boot ROM programs');
  });

  group('the rate the channel is programmed to', () {
    test("the boot ROM's default divisor is 19200 baud at 11.0592 MHz", () {
      final ch = SciChannel(name: 'SCI1', base: 0xFFFFB8, vectorBase: 56);
      ch.brr = 0x11; // what sci_init_channel() writes
      ch.smr = 0x00; // async, 8N1, phi/1
      expect(sciBaudAt(ch, 11059200), 19200);
    });

    test('the clock select divides it', () {
      final ch = SciChannel(name: 'SCI1', base: 0xFFFFB8, vectorBase: 56);
      ch.brr = 0x11;
      for (final entry in {0: 19200, 1: 4800, 2: 1200, 3: 300}.entries) {
        ch.smr = entry.key;
        expect(sciBaudAt(ch, 11059200), entry.value,
            reason: 'CKS ${entry.key}');
      }
    });

    test('a nonsensical clock gives no rate rather than a wrong one', () {
      final ch = SciChannel(name: 'SCI1', base: 0xFFFFB8, vectorBase: 56);
      ch.brr = 0x11;
      expect(sciBaudAt(ch, 0), 0);
      expect(sciBaudAt(ch, -1), 0);
    });
  });

  group('moving bytes', () {
    late H8Cpu cpu;
    late SciChannel ch;
    late FakePort port;
    late List<int> out;

    setUp(() {
      cpu = H8Cpu();
      ch = cpu.sci[1];
      port = FakePort();
      out = <int>[];
      ch.onTransmit = out.add;
      ch.brr = 0x11;
      ch.smr = 0x00;
      ch.scr = SciControl.te | SciControl.re;
    });

    test('what the channel transmits reaches the port', () {
      // Load TDR and clear TDRE, which is how the firmware starts a byte.
      ch.tdr = 0x41;
      ch.ssr &= ~SciStatus.tdre;
      run(cpu, ch, port, out, 4000);

      expect(port.written, contains(0x41));
    });

    test('what arrives at the port reaches the receiver', () {
      port.pending.addAll('EB'.codeUnits);

      // Read the bytes out the way the firmware does: when RDRF is set,
      // read RDR and then clear the flag by writing a zero to it.
      final got = <int>[];
      for (var i = 0; i < 60000; i++) {
        cpu.step();
        if (i % 200 == 0) {
          pumpSciBridge(
            channel: ch,
            outgoing: out,
            phiHz: 11059200,
            setBaud: port.setBaud,
            drain: port.drain,
            send: port.send,
          );
        }
        if ((ch.ssr & SciStatus.rdrf) != 0) {
          got.add(cpu.readB(ch.rdrAddr));
          cpu.writeB(ch.ssrAddr, 0xFF & ~SciStatus.rdrf);
        }
      }
      expect(String.fromCharCodes(got), 'EB');
    });

    test('the port is not told a rate it is already at', () {
      run(cpu, ch, port, out, 2000);
      expect(port.baudHistory, [19200]);
    });

    test('a rate change follows the channel', () {
      run(cpu, ch, port, out, 1000);
      expect(port.baud, 19200);

      ch.brr = 0x08; // what 'J08' would program
      run(cpu, ch, port, out, 1000);
      expect(port.baud, sciBaudAt(ch, 11059200));
      expect(port.baudHistory.length, 2);
    });

    test('nothing is sent when the channel has said nothing', () {
      run(cpu, ch, port, out, 2000);
      expect(port.written, isEmpty);
    });
  });
  _pacedRunHzTests();
}

// The clock a bridged pair has to be paced to.
//
// Two simulators joined by a socket only keep time if both are paced to the
// clock they are modelled at. At "Max" each advances at whatever rate its
// current workload allows, the two drift, and a frame split across a pump
// boundary leaves an inter-byte gap past the far end's byte timeout -- which
// is how a V3 pair came to draw its selector letters in part, leave the
// boxes empty, and once call a matching version string a mismatch.
void _pacedRunHzTests() {
  group('the clock a bridged run paces to', () {
    const phi = 11059200;

    test('an explicit Run speed always wins, bridged or not', () {
      for (final bridged in [false, true]) {
        expect(
            pacedRunHz(
                chosenHz: 8000000, bridgedToSocket: bridged, phiHz: phi),
            8000000,
            reason: 'the user asked for 8 MHz; bridged was $bridged');
      }
    });

    test('one simulator on its own still runs flat out', () {
      expect(
          pacedRunHz(chosenHz: 0, bridgedToSocket: false, phiHz: phi), 0,
          reason: 'Max is the right default with nothing on the other end');
    });

    test('a socket-bridged pair falls back to the modelled clock', () {
      expect(pacedRunHz(chosenHz: 0, bridgedToSocket: true, phiHz: phi), phi);
    });

    test('the fallback keeps the gap inside the module byte timeout', () {
      // GRA1 = H'FFFF at phi/8, restarted on every byte received.
      const byteTimeout = 65536 * 8;
      // A pump boundary can cost two 10ms frame budgets.
      final gapPaced = (2 * phi * 0.010).round();
      expect(gapPaced, lessThan(byteTimeout),
          reason: 'paced to phi, a split frame survives the far end\'s wait');
      // What Max measured at, on the machine image, per 10ms budget.
      const maxCyclesPerBudget = 407277;
      expect(2 * maxCyclesPerBudget, greaterThan(byteTimeout),
          reason: 'at Max the same split trips it, which is the bug');
    });

    test('an unknown phi is not paced to zero, which would stall the CPU', () {
      expect(pacedRunHz(chosenHz: 0, bridgedToSocket: true, phiHz: 0), 0);
    });

    test('ends holding each other\'s clocks stop pacing to the wall', () {
      // The fallback above makes two clocks agree by making each of them
      // agree with a third, which only works where the host can deliver phi
      // to both windows at once. Where the two ends are holding each other
      // directly there is nothing left for the wall clock to do, and asking
      // for a rate the host may not reach would only add jitter.
      expect(
          pacedRunHz(
              chosenHz: 0,
              bridgedToSocket: true,
              phiHz: phi,
              clockHeld: true),
          0);
    });

    test('a Run speed still wins over the clock agreement', () {
      // Deliberately slowing a simulator down to watch it is a thing people
      // want, and the agreement does not stop them: it bounds how far apart
      // the two ends get, and a pair both paced to 1 MHz is still a pair.
      expect(
          pacedRunHz(
              chosenHz: 1000000,
              bridgedToSocket: true,
              phiHz: phi,
              clockHeld: true),
          1000000);
    });
  });

  group('how often the bridge has to be emptied', () {
    const phi = 11059200;

    SciChannel at57600() {
      final ch = SciChannel(name: 'SCI0', base: 0xFFFFB0, vectorBase: 52);
      ch.smr = 0x00;
      ch.brr = 0x05; // 57600 baud at phi
      return ch;
    }

    test('nothing bridged asks for nothing', () {
      expect(bridgePumpStates(channel: at57600(), bridged: false), 0);
    });

    test('half a character, so no byte waits longer than the line', () {
      final ch = at57600();
      expect(ch.statesPerChar, 1920);
      expect(bridgePumpStates(channel: ch, bridged: true), 960);
    });

    test('a channel the firmware has not set up yet still gets a floor', () {
      // BRR H'FF is the reset divisor: a rate, but not one anyone chose.
      final ch = SciChannel(name: 'SCI0', base: 0xFFFFB0, vectorBase: 52);
      expect(bridgePumpStates(channel: ch, bridged: true), greaterThan(0));
    });

    test('it follows the rate, because the download protocol changes it', () {
      final slow = at57600()..brr = 0x47; // 9600 baud
      final fast = at57600();
      expect(bridgePumpStates(channel: slow, bridged: true),
          greaterThan(bridgePumpStates(channel: fast, bridged: true)),
          reason: 'a slower line can be left alone for longer');
    });

    test('well inside the window state H\'0D gives the module', () {
      // H'2351F4 called with 8: eight turns of a 425-deep loop of four
      // register instructions, sixteen states a turn off a two-state bus,
      // plus the host service each time round. Measured on the machine
      // image at 87,777 states at its shortest. The pump interval has to
      // be a small fraction of that or a byte handed over at the wrong
      // moment arrives after the machine has given up on the module.
      const shortestWindow = 87777;
      final interval = bridgePumpStates(channel: at57600(), bridged: true);
      expect(interval * 20, lessThan(shortestWindow),
          reason: 'at least twenty pumps inside the window');
      // What it was before: bytes moved only at the frame's edges.
      final frame = (phi * 0.016).round();
      expect(frame, greaterThan(shortestWindow),
          reason: 'a whole frame overruns the window, which was the bug');
    });
  });
}
