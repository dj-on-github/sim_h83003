// The foot control and the bobbin winder switch.
//
// Two inputs nothing was driving. The pedal is A/D channel 2 gated by P4
// bit 5, which `pedal_scan` (H'20946E) turns into PEDAL_MODE; the winder is
// bit 3 of the bus latch, which `presser_switch_read` (H'209444) turns into
// bit 0 of SPEED_FLAGS. The winder's line is active low and the V3 dump
// leaves it low, so before this the machine believed the winder was engaged
// from the moment it booted and answered the pedal with message H'1A.
//
// Every expectation below that says what the firmware does was taken by
// running the firmware, not by reading it. The reconstruction's own comment
// on `pedal_scan` calls its flag `idle` and describes it as every stepper
// being still; the code asks for three busy bytes to be non-zero, which is
// the opposite, and the modes the firmware actually produces standing still
// are what is asserted here.

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/hex_files.dart';
import 'package:sim_h83003/i2c_eeprom.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';

/// PEDAL_MODE -- the zone the firmware has settled on.
const int pedalMode = 0xFFFEC3;

/// PEDAL_FLAGS -- bit 4 is the pressed line.
const int pedalFlags = 0xFFFEC4;

/// MOTOR_MODE.
const int motorMode = 0xFFFEC6;

/// SPEED_FLAGS -- bit 0 is the bobbin winder.
const int speedFlags = 0xFFFEC7;

void main() {
  group('the pedal on its own', () {
    test('both inputs are driven from the start', () {
      final f = FootControl();
      final channels = <int, int>{};
      final pins = <int, bool>{};
      f.holdChannel = (ch, v) => channels[ch] = v;
      f.holdPin = (addr, bit, high) => pins[addr << 8 | bit] = high;
      f.apply();
      expect(channels[FootControl.pedalChannel], PedalZone.released.reading);
      expect(pins[FootControl.gateDr << 8 | FootControl.gateBit], isFalse,
          reason: 'a real machine, pedal plugged in and at rest, reads 0');
    });

    test('the line is up while the pedal or the reverse button is down', () {
      final f = FootControl();
      bool? line;
      int? reading;
      f.holdPin = (addr, bit, high) => line = high;
      f.holdChannel = (ch, v) => reading = v;
      for (final z in PedalZone.values) {
        f.zone = z;
        expect(line, z != PedalZone.released, reason: z.label);
      }
      f.pluggedIn = false;
      expect(line, isFalse, reason: 'a pedal that is not there does nothing');
      expect(reading, 0);
      f.reverseDown = true;
      expect(line, isTrue, reason: 'the button has no need of the pedal');
      f.reverseDown = false;
      expect(line, isFalse);
    });

    test('the zones are in order and do not overlap', () {
      // The readings this class presents must each land in a different one
      // of the firmware's six bands, or two of the UI's positions would be
      // the same position.
      final readings = PedalZone.values.map((z) => z.reading).toList();
      expect(readings, orderedEquals(List.of(readings)..sort()));
      expect(readings.toSet().length, readings.length);
      // The band edges from the comparisons in pedal_scan.
      const edges = [0x00, 0x24, 0x42, 0x57, 0x64, 0xD2];
      for (var i = 0; i < PedalZone.values.length; i++) {
        final r = PedalZone.values[i].reading;
        expect(r, greaterThanOrEqualTo(edges[i]));
        if (i + 1 < edges.length) expect(r, lessThan(edges[i + 1]));
      }
    });
  });

  group('the winder on its own', () {
    test('off holds the line high, because the switch is active low', () {
      final w = BobbinWinder();
      final held = <int, bool>{};
      w.holdLatch = (bit, high) => held[bit] = high;
      w.apply();
      expect(w.isOff, isTrue, reason: 'a machine about to sew has it away');
      expect(held[BobbinWinder.latchBit], isTrue);
      w.position = WinderPosition.engaged;
      expect(held[BobbinWinder.latchBit], isFalse);
    });
  });

  group('against the real firmware', () {
    final dump = File('bernina_artista180/applicationv3/'
        'MemoryDump-SewingMachine-2026-08-16_13-07-11.bin');
    final have = dump.existsSync();

    H8Cpu boot() {
      final cpu = H8Cpu();
      cpu.attachKeypad(Keypad());
      cpu.attachEeprom(I2cEeprom());
      loadRawBinary(dump.readAsBytesSync(), 0, cpu.mem.poke);
      final p4 = H8Cpu.ports.firstWhere((p) => p.name == '4');
      cpu.setPin(p4.drAddr, 7, true);
      cpu.reset();
      return cpu;
    }

    void run(H8Cpu cpu, int n) {
      for (var i = 0; i < n && !cpu.halted; i++) {
        cpu.step();
      }
    }

    /// A machine that has finished its bring-up, with every sensor this
    /// file cares about attached and set as a machine about to sew has it:
    /// winder away, foot down, pedal plugged in and let go.
    H8Cpu ready() {
      final cpu = boot();
      cpu.attachNeedle(NeedleShaft());
      cpu.attachPresserFoot(PresserFoot());
      cpu.attachBobbinWinder(BobbinWinder());
      cpu.attachFootControl(FootControl());
      cpu.presserFoot!.position = FootPosition.lowered;
      run(cpu, 40000000);
      return cpu;
    }

    test('the winder switch reaches SPEED_FLAGS, and parks the motor', () {
      final cpu = boot();
      cpu.attachBobbinWinder(BobbinWinder());
      final w = cpu.bobbinWinder!;
      run(cpu, 40000000);
      expect(cpu.peekBus(speedFlags) & 0x01, 0,
          reason: 'swung away, bit 0 is clear');
      expect(cpu.peekBus(motorMode), 0x00);

      w.position = WinderPosition.engaged;
      run(cpu, 2000000);
      expect(cpu.peekBus(speedFlags) & 0x01, 0x01,
          reason: 'engaged pulls the line low, which SETS the flag');
      expect(cpu.peekBus(motorMode), 0x05,
          reason: 'winding is motor mode 5, and nothing else may sew');

      w.position = WinderPosition.off;
      run(cpu, 2000000);
      expect(cpu.peekBus(speedFlags) & 0x01, 0);
      expect(cpu.peekBus(motorMode), 0x00,
          reason: 'and swinging it away again lets the motor go');
    }, skip: have ? false : 'needs the machine dump');

    test('the pressed line gates the pedal entirely', () {
      final cpu = ready();
      final f = cpu.footControl!;
      f.pluggedIn = false;
      run(cpu, 2000000);
      expect(cpu.peekBus(pedalFlags) & 0x10, 0,
          reason: 'P4 bit 5 low, so PEDAL_FLAGS bit 4 is clear');
      // The reading put on the channel by hand, with the line left down:
      // what is being asked is whether the firmware believes it.

      for (final z in PedalZone.values) {
        cpu.adc.setInput8(FootControl.pedalChannel, z.reading);
        run(cpu, 3000000);
        expect(cpu.peekBus(pedalMode), 0x00,
            reason: 'with the line down, ${z.label} must still read as off');
      }

      f.pluggedIn = true;
      run(cpu, 2000000);
      expect(cpu.peekBus(pedalFlags) & 0x10, 0,
          reason: 'plugged in and at rest is the same');
      f.zone = PedalZone.touch;
      run(cpu, 2000000);
      expect(cpu.peekBus(pedalFlags) & 0x10, 0x10);
    }, skip: have ? false : 'needs the machine dump');

    test('each zone gives the mode the firmware gives it standing still', () {
      // Measured, not inferred. The top three zones all come out as mode 1
      // because the flag `pedal_scan` builds wants three busy bytes to be
      // non-zero and nothing is moving -- see [FootControl].
      const expected = {
        PedalZone.released: 0x00,
        PedalZone.touch: 0x01,
        PedalZone.slow: 0x02,
        PedalZone.medium: 0x01,
        PedalZone.fast: 0x01,
        PedalZone.floor: 0x01,
      };
      final cpu = ready();
      final f = cpu.footControl!;
      for (final z in PedalZone.values) {
        f.zone = z;
        run(cpu, 3000000);
        expect(cpu.peekBus(pedalMode), expected[z],
            reason: 'pedal ${z.label}, reading '
                "H'${z.reading.toRadixString(16).toUpperCase()}");
        f.zone = PedalZone.released;
        run(cpu, 2000000);
        expect(cpu.peekBus(pedalMode), 0x00,
            reason: 'letting go is mode 0 again');
      }
    }, skip: have ? false : 'needs the machine dump');

    test('the reverse key starts a run, with or without the pedal', () {
      // pedal_hold_service (H'2099FA) is the reverse button's start: hold
      // it and H'114DDC climbs by two a millisecond until H'3E8, where the
      // mode is forced to 5 and latched. Its gates are the module present,
      // the module not holding the machine, the winder off, the foot down,
      // the pressed line up, which the key sees to, and the pedal's own
      // reading at rest.
      //
      // The two module flags are poked here rather than reached through a
      // module: bit 0 is set once in the whole ROM, by module_restart when
      // the module has answered, and bit 5 is cleared by the run state
      // machine when it reaches state H'0C. Nothing else writes either.
      final cpu = ready();
      final keypad = cpu.keypad!;
      final reverse = Keypad.panelKeys.firstWhere((k) => k.code == 0x7B);
      void setModuleReady() {
        cpu.mem.poke(pedalFlags, (cpu.peekBus(pedalFlags) | 0x01) & ~0x20);
      }

      setModuleReady();
      run(cpu, 1000000);
      keypad.setDown(reverse, true);
      for (var i = 0; i < 8 && cpu.peekBus(pedalMode) != 0x05; i++) {
        run(cpu, 2000000);
      }
      keypad.setDown(reverse, false);
      run(cpu, 2000000);
      expect(cpu.peekBus(pedalMode), 0x05,
          reason: 'held long enough, the reverse key asks for a full run');
      expect(cpu.peekBus(motorMode), isNot(0x00),
          reason: 'and the motor goes, with the key already back up');

      // And unplugged it is the same, because the key raises the line.
      final bare = ready();
      bare.footControl!.pluggedIn = false;
      bare.mem.poke(pedalFlags, (bare.peekBus(pedalFlags) | 0x01) & ~0x20);
      run(bare, 1000000);
      bare.keypad!.setDown(reverse, true);
      expect(bare.footControl!.pressed, isTrue);
      for (var i = 0; i < 8 && bare.peekBus(pedalMode) != 0x05; i++) {
        run(bare, 2000000);
      }
      bare.keypad!.setDown(reverse, false);
      expect(bare.footControl!.pressed, isFalse);
      expect(bare.peekBus(pedalMode), 0x05);
    }, skip: have ? false : 'needs the machine dump');

    test('pressing the pedal starts the motor', () {
      // The point of the whole exercise: with the winder away and the foot
      // down, a press moves MOTOR_MODE off zero. It does not stay at 1 --
      // A/D channel 3 is the tacho and reads nothing, so the firmware
      // brakes to 4 -- but it is the firmware deciding to run, which is
      // what no amount of clicking could make it do before.
      final cpu = ready();
      expect(cpu.peekBus(motorMode), 0x00);
      cpu.footControl!.zone = PedalZone.floor;
      run(cpu, 3000000);
      expect(cpu.peekBus(motorMode), isNot(0x00),
          reason: 'the pedal is what starts the main motor');
    }, skip: have ? false : 'needs the machine dump');
  });
}
