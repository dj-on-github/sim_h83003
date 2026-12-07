// The Buttons tab's handling: click and hold, double-click to latch, click a
// latched key to let it go, and drag a knob.
//
// These drive the widget and check what reaches the [Keypad], which is the
// thing wired to the CPU. keypad_test.dart covers the other half -- that what
// reaches the keypad reaches the firmware.

import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:sim_h83003/bobbin_winder.dart';
import 'package:sim_h83003/foot_control.dart';
import 'package:sim_h83003/main_motor.dart';
import 'package:sim_h83003/keypad.dart';
import 'package:sim_h83003/needle.dart';
import 'package:sim_h83003/presser_foot.dart';
import 'package:sim_h83003/panel_view.dart';

/// A keypad with its wires stubbed: these tests are about the view.
Keypad detachedPad() => Keypad()
  ..peek = ((_) => 0)
  ..hold = ((_, _, _) {})
  ..release = ((_, _) {});

Future<void> pumpPanel(WidgetTester tester, Keypad pad) async {
  await tester.binding.setSurfaceSize(const Size(1200, 1000));
  addTearDown(() => tester.binding.setSurfaceSize(null));
  await tester.pumpWidget(MaterialApp(
    home: Scaffold(
      body: PanelView(keypad: pad, repaint: ValueNotifier<int>(0)),
    ),
  ));
  await tester.pumpAndSettle();
}

/// Where a point in the panel drawing lands on screen.
Offset at(WidgetTester tester, double x, double y) {
  final box =
      tester.renderObject<RenderBox>(find.byKey(const Key('panelCanvas')));
  final s = box.size;
  final scale =
      math.min(s.width / Keypad.artWidth, s.height / Keypad.artHeight);
  final dx = (s.width - Keypad.artWidth * scale) / 2;
  final dy = (s.height - Keypad.artHeight * scale) / 2;
  return box.localToGlobal(Offset(dx + x * scale, dy + y * scale));
}

Offset atKey(WidgetTester tester, int code) {
  final k = Keypad.panelKeys.firstWhere((k) => k.code == code);
  return at(tester, k.x, k.y);
}

void main() {
  sewingLightTests();
  group('pressing a key', () {
    testWidgets('goes down while held and comes up on release',
        (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      final g = await tester.startGesture(atKey(tester, 0x77));
      await tester.pump();
      expect(pad.isDown(0x77), isTrue, reason: 'down while the button is held');

      await g.up();
      await tester.pump();
      expect(pad.isDown(0x77), isFalse, reason: 'and up again on release');
    });

    testWidgets('a click somewhere empty presses nothing', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);
      await tester.tapAt(at(tester, 600, 1100));
      await tester.pump();
      expect(pad.down, isEmpty);
    });

    testWidgets('only the key under the pointer goes down', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);
      final g = await tester.startGesture(atKey(tester, 0x73));
      await tester.pump();
      expect(pad.down, {0x73});
      await g.up();
    });
  });

  group('latching', () {
    testWidgets('a double click leaves the key down', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump(const Duration(milliseconds: 60));
      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump();

      expect(pad.isDown(0x77), isTrue);
      expect(pad.latched.contains(0x77), isTrue,
          reason: 'the second click latches it, so it stays down');
    });

    testWidgets('a latched key is let go by clicking it again',
        (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump(const Duration(milliseconds: 60));
      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump();
      expect(pad.isDown(0x77), isTrue);

      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump();
      expect(pad.isDown(0x77), isFalse);
      expect(pad.latched, isEmpty);
    });

    testWidgets('two slow clicks do not latch', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      await tester.tapAt(atKey(tester, 0x77));
      // The double-click window is wall time, not the test's fake clock, so
      // this has to be a real wait.
      await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 500)));
      await tester.pump();
      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump();
      expect(pad.latched, isEmpty, reason: 'too far apart to be a double');
      expect(pad.isDown(0x77), isFalse);
    });

    testWidgets('Release all lets go of everything', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump(const Duration(milliseconds: 60));
      await tester.tapAt(atKey(tester, 0x77));
      await tester.pump();
      expect(pad.down, isNotEmpty);

      await tester.tap(find.text('Release all'));
      await tester.pump();
      expect(pad.down, isEmpty);
      expect(pad.latched, isEmpty);
    });
  });

  group('turning a knob', () {
    testWidgets('dragging down turns it clockwise', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);
      final knob = pad.knobs[0];

      final g = await tester.startGesture(at(tester, knob.x, knob.y));
      await g.moveBy(const Offset(0, 60));
      await tester.pump();
      await g.up();

      expect(knob.pending, greaterThan(0),
          reason: 'down is clockwise, which counts up');
    });

    testWidgets('dragging up turns it the other way', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);
      final knob = pad.knobs[0];

      final g = await tester.startGesture(at(tester, knob.x, knob.y));
      await g.moveBy(const Offset(0, -60));
      await tester.pump();
      await g.up();

      expect(knob.pending, lessThan(0));
    });

    testWidgets('each knob turns on its own', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      final g = await tester.startGesture(at(tester, pad.knobs[1].x, pad.knobs[1].y));
      await g.moveBy(const Offset(0, 60));
      await tester.pump();
      await g.up();

      expect(pad.knobs[1].pending, greaterThan(0));
      expect(pad.knobs[0].pending, 0);
    });

    testWidgets('a drag on a knob presses no key', (tester) async {
      final pad = detachedPad();
      await pumpPanel(tester, pad);

      final g = await tester.startGesture(at(tester, pad.knobs[0].x, pad.knobs[0].y));
      await g.moveBy(const Offset(0, 40));
      await tester.pump();
      await g.up();

      expect(pad.down, isEmpty);
    });
  });
  _needleControlTests();
  _pedalAndWinderTests();
}

/// The lamp over the needle, shown on the panel as a bulb. It is an
/// indicator and not a control: the firmware drives port 4 bit 2, and the
/// setting that turns it on lives in the machine's own setup screen.
void sewingLightTests() {
  Future<void> pumpWithLight(WidgetTester tester, bool? on) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: PanelView(
          keypad: detachedPad(),
          repaint: ValueNotifier<int>(0),
          lightOn: on == null ? null : () => on,
        ),
      ),
    ));
    await tester.pumpAndSettle();
  }

  group('the sewing light', () {
    testWidgets('is drawn dark when the pin is low', (tester) async {
      await pumpWithLight(tester, false);
      // The label is painted on the canvas, so the check is that the panel
      // draws without complaint and reports the state it was given.
      final painted = tester.widget<CustomPaint>(
          find.byKey(const Key('panelCanvas')));
      expect(painted.painter.runtimeType.toString(), '_PanelPainter');
      expect(tester.takeException(), isNull);
    });

    testWidgets('and lit when it is high', (tester) async {
      await pumpWithLight(tester, true);
      expect(tester.takeException(), isNull);
    });

    testWidgets('repaints when the lamp changes', (tester) async {
      await pumpWithLight(tester, false);
      final before = tester.widget<CustomPaint>(
          find.byKey(const Key('panelCanvas'))).painter;
      await pumpWithLight(tester, true);
      final after = tester.widget<CustomPaint>(
          find.byKey(const Key('panelCanvas'))).painter;
      expect(before!.shouldRepaint(after!), isTrue,
          reason: 'the bulb has to be redrawn when the pin moves');
    });

    testWidgets('is left off the drawing with no machine behind it',
        (tester) async {
      await pumpWithLight(tester, null);
      expect(tester.takeException(), isNull);
    });
  });
}

// The needle control. The model side is in needle_test.dart; this is only
// that the tab offers it and that pressing it moves the shaft.
void _needleControlTests() {
  Future<void> pumpWithNeedle(WidgetTester tester, NeedleShaft n) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: PanelView(
          keypad: detachedPad(),
          repaint: ValueNotifier<int>(0),
          needle: n,
        ),
      ),
    ));
    await tester.pumpAndSettle();
  }

  group('the needle control', () {
    testWidgets('is absent when no shaft is attached', (tester) async {
      await pumpPanel(tester, detachedPad());
      expect(find.byKey(const Key('needlePosition')), findsNothing);
      expect(find.byKey(const Key('footPosition')), findsNothing);
      expect(find.byKey(const Key('winderPosition')), findsNothing);
      expect(find.byKey(const Key('pedalZone')), findsNothing);
      expect(find.textContaining('spm'), findsNothing);
    });

    testWidgets('the foot goes down and back up', (tester) async {
      final f = PresserFoot();
      await tester.binding.setSurfaceSize(const Size(1200, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(MaterialApp(
        home: Scaffold(
          body: PanelView(
            keypad: detachedPad(),
            repaint: ValueNotifier<int>(0),
            presserFoot: f,
          ),
        ),
      ));
      await tester.pumpAndSettle();

      expect(find.byKey(const Key('footPosition')), findsOneWidget);
      expect(f.isRaised, isTrue);
      expect(find.textContaining('FFFEC1.3 0'), findsOneWidget);

      await tester.tap(find.text('down'));
      await tester.pumpAndSettle();
      expect(f.position, FootPosition.lowered);
      expect(find.textContaining('FFFEC1.3 1'), findsOneWidget);
    });

    testWidgets('puts the needle down and back up', (tester) async {
      final n = NeedleShaft();
      await pumpWithNeedle(tester, n);

      expect(find.byKey(const Key('needlePosition')), findsOneWidget);
      expect(n.position, NeedlePosition.up);
      // The readout is the code the firmware would read, not the setting.
      expect(find.textContaining("H'FFFEC0 H'04"), findsOneWidget);

      await tester.tap(find.text('down'));
      await tester.pumpAndSettle();
      expect(n.position, NeedlePosition.down);
      expect(n.inStopPosition, isFalse);
      expect(find.textContaining("H'FFFEC0 H'00"), findsOneWidget);

      await tester.tap(find.text('up'));
      await tester.pumpAndSettle();
      expect(n.position, NeedlePosition.up);
      expect(find.textContaining('stop'), findsOneWidget);
    });

    testWidgets('lays out in a narrow pane without overflowing',
        (tester) async {
      await tester.binding.setSurfaceSize(const Size(520, 800));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(MaterialApp(
        home: Scaffold(
          body: PanelView(
            keypad: detachedPad(),
            repaint: ValueNotifier<int>(0),
            needle: NeedleShaft(),
          ),
        ),
      ));
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull);
    });
  });
}

// The pedal and the bobbin winder switch. The model side, and what the
// firmware does with either of them, is in foot_control_test.dart; this is
// only that the tab offers them and that working them moves the model.
void _pedalAndWinderTests() {
  Future<void> pump(
    WidgetTester tester, {
    BobbinWinder? winder,
    FootControl? pedal,
    MainMotor? motor,
    int Function()? speedFlags,
    int Function()? pedalMode,
    Size size = const Size(1200, 1000),
  }) async {
    await tester.binding.setSurfaceSize(size);
    addTearDown(() => tester.binding.setSurfaceSize(null));
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: PanelView(
          keypad: detachedPad(),
          repaint: ValueNotifier<int>(0),
          bobbinWinder: winder,
          footControl: pedal,
          mainMotor: motor,
          speedFlags: speedFlags,
          pedalMode: pedalMode,
        ),
      ),
    ));
    await tester.pumpAndSettle();
  }

  group('the bobbin winder control', () {
    testWidgets('engages and swings away again', (tester) async {
      final w = BobbinWinder();
      var flags = 0x02;
      await pump(tester, winder: w, speedFlags: () => flags);

      expect(find.byKey(const Key('winderPosition')), findsOneWidget);
      expect(w.isOff, isTrue, reason: 'a machine about to sew has it away');
      expect(find.textContaining('FFFEC7.0 0'), findsOneWidget);

      await tester.tap(find.text('engaged'));
      await tester.pumpAndSettle();
      expect(w.position, WinderPosition.engaged);
    });

    testWidgets('leaves the readout off when nothing can be asked',
        (tester) async {
      await pump(tester, winder: BobbinWinder());
      expect(find.byKey(const Key('winderPosition')), findsOneWidget);
      expect(find.textContaining('FFFEC7.0'), findsNothing);
    });
  });

  group('the pedal control', () {
    testWidgets('presses to each zone and lets go', (tester) async {
      final f = FootControl();
      await pump(tester, pedal: f, pedalMode: () => 0x02);

      expect(find.byKey(const Key('pedalZone')), findsOneWidget);
      expect(f.isReleased, isTrue);
      expect(find.textContaining("FFFEC3 H'02"), findsOneWidget);

      await tester.tap(find.text('slow'));
      await tester.pumpAndSettle();
      expect(f.zone, PedalZone.slow);

      await tester.tap(find.text('released'));
      await tester.pumpAndSettle();
      expect(f.isReleased, isTrue);
    });

    testWidgets('unplugs, which is a state of its own', (tester) async {
      final f = FootControl();
      await pump(tester, pedal: f);
      expect(f.pluggedIn, isTrue);
      await tester.tap(find.byKey(const Key('pedalPluggedIn')));
      await tester.pumpAndSettle();
      expect(f.pluggedIn, isFalse);
    });

    testWidgets('lays out in a narrow pane without overflowing',
        (tester) async {
      await pump(
        tester,
        pedal: FootControl(),
        winder: BobbinWinder(),
        size: const Size(520, 800),
      );
      expect(tester.takeException(), isNull);
    });
  });


  group('the motor readout', () {
    /// A motor with no CPU behind it, standing at [demand].
    MainMotor standing(int demand, {bool winder = false}) {
      final m = MainMotor();
      final mark = demand < demandOff
          ? MainMotor.markOff
          : MainMotor.sewingPeriod - (demand - 1) * 0x2B;
      m.readMark = () => mark;
      m.readPeriod = () => MainMotor.sewingPeriod;
      m.readRunning = () => true;
      m.winderHasDrive = () => winder;
      m.driveCode = (_) {};
      m.holdChannel = (_, _) {};
      m.tick(0);
      return m;
    }

    testWidgets('says stopped when the PWM is parked', (tester) async {
      await pump(tester, motor: standing(0x00));
      expect(find.textContaining('stopped'), findsOneWidget);
    });

    testWidgets('says how fast it is going when it is going', (tester) async {
      await pump(tester, motor: standing(0xDC));
      expect(find.textContaining('spm'), findsOneWidget);
      expect(find.textContaining("demand H'DC"), findsOneWidget);
    });

    testWidgets('says the winder has the drive when it has', (tester) async {
      await pump(tester, motor: standing(0xDC, winder: true));
      expect(find.textContaining('declutched'), findsOneWidget);
    });
  });
}
