// Smoke tests: the app builds, the IO pane keeps its fixed width, and the
// memory view can be pinned instead of chasing the PC.

import 'dart:ui' show PointerDeviceKind;
import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:sim_h83003/main.dart';
import 'package:sim_h83003/h8300h.dart';
import 'package:sim_h83003/sim_config.dart';

H8Cpu touchMachine(WidgetTester tester) {
  final page = tester.state(find.byType(SimulatorPage));
  // ignore: avoid_dynamic_calls
  return (page as dynamic).cpu as H8Cpu;
}

Future<void> openTouchScreen(WidgetTester tester, {Uint8List? image}) async {
  await tester.binding.setSurfaceSize(const Size(1400, 1000));
  addTearDown(() => tester.binding.setSurfaceSize(null));
  await tester.pumpWidget(
    SimH8App(
      startup: image == null
          ? null
          : (path: 'calibrated.bin', bytes: image, error: null),
      config: const SimConfig(
        views: ViewConfig(memory: false, disassembly: false, screen: true),
      ),
    ),
  );
  await tester.pumpAndSettle();
}

Finder touchSurface() => find.byKey(const Key('lcdTouchSurface'));

void main() {
  testWidgets('loaded V2 calibration aligns touches and remains adjustable', (
    tester,
  ) async {
    final image = Uint8List(0x57FFB0);
    image.setRange(0x57FFA0, 0x57FFB0, [
      63,
      171,
      158,
      192,
      63,
      202,
      197,
      180,
      193,
      17,
      190,
      56,
      195,
      24,
      196,
      112,
    ]);
    final calibration = ByteData.sublistView(image, 0x57FFA0, 0x57FFB0);
    await openTouchScreen(tester, image: image);
    final rect = tester.getRect(touchSurface());
    for (final point in [
      const Offset(160, 120),
      const Offset(45, 180),
      const Offset(270, 60),
    ]) {
      final gesture = await tester.startGesture(
        rect.topLeft +
            Offset(point.dx / 320 * rect.width, point.dy / 240 * rect.height),
      );
      await tester.pump();
      final inputs = touchMachine(tester).adc.inputs;
      final x =
          (inputs[5] >> 2) * calibration.getFloat32(0, Endian.big) +
          calibration.getFloat32(8, Endian.big);
      final y =
          (inputs[4] >> 2) * calibration.getFloat32(4, Endian.big) +
          calibration.getFloat32(12, Endian.big);
      expect(x, closeTo(point.dx, 2));
      expect(y, closeTo(point.dy, 2));
      await gesture.up();
      await tester.pump();
    }
    await tester.tap(find.text('Calibrate'));
    await tester.pumpAndSettle();
    await tester.enterText(find.widgetWithText(TextField, 'Y at top'), '70');
    await tester.enterText(find.widgetWithText(TextField, 'Y at bottom'), 'F0');
    await tester.tap(find.text('Apply'));
    await tester.pumpAndSettle();
    final gesture = await tester.startGesture(tester.getCenter(touchSurface()));
    await tester.pump();
    expect(touchMachine(tester).adc.inputs[4] >> 2, 0xB0);
    await gesture.up();
    await tester.pump();
  });

  testWidgets('stationary display contacts release without needing a drag', (
    tester,
  ) async {
    await openTouchScreen(tester);
    for (final kind in [PointerDeviceKind.mouse, PointerDeviceKind.touch]) {
      final gesture = await tester.startGesture(
        tester.getCenter(touchSurface()),
        kind: kind,
      );
      await tester.pump(const Duration(milliseconds: 150));
      expect(touchMachine(tester).adc.inputs[4], greaterThan(0));
      expect(touchMachine(tester).adc.inputs[5], greaterThan(0));
      await gesture.up();
      await tester.pump();
      expect(touchMachine(tester).adc.inputs.take(2), [0, 0]);
      expect(touchMachine(tester).adc.inputs.skip(4).take(2), [0, 0]);
    }
  });

  testWidgets(
    'display touch stays pressed when a drag wins the gesture arena',
    (tester) async {
      await openTouchScreen(tester);
      final gesture = await tester.startGesture(
        tester.getCenter(touchSurface()),
        kind: PointerDeviceKind.mouse,
      );
      await tester.pump(const Duration(milliseconds: 150));
      expect(find.textContaining('touch  ('), findsOneWidget);
      expect(touchMachine(tester).adc.inputs[4], greaterThan(0));
      expect(touchMachine(tester).adc.inputs[5], greaterThan(0));
      final oldX = touchMachine(tester).adc.inputs[5];
      await gesture.moveBy(const Offset(50, 0));
      await tester.pump();
      expect(touchMachine(tester).adc.inputs[4], greaterThan(0));
      expect(touchMachine(tester).adc.inputs[5], greaterThan(oldX));
      await gesture.up();
      await tester.pump();
      expect(touchMachine(tester).adc.inputs.take(2), [0, 0]);
      expect(touchMachine(tester).adc.inputs.skip(4).take(2), [0, 0]);
    },
  );

  testWidgets('display touch reaches worker ADC and changes the framebuffer', (
    tester,
  ) async {
    await openTouchScreen(tester);
    final cpu = touchMachine(tester);
    cpu.writeL(0, 0x100);
    const code = [
      0xF8, 0x35, // MOV.B #SCAN|ADST|CH5,R0L
      0x38, 0xE8, // MOV.B R0L,@ADCSR:8
      0x28, 0xE0, // MOV.B @ADDRAH:8,R0L
      0x6A, 0xA8, 0x00, 0x04, 0x00, 0x00, // MOV.B R0L,@040000:24
      0x28, 0xE2, // MOV.B @ADDRBH:8,R0L
      0x6A, 0xA8, 0x00, 0x04, 0x00, 0x01, // MOV.B R0L,@040001:24
      0x40, 0xEE, // BRA back to ADDRAH read
    ];
    for (var i = 0; i < code.length; i++) {
      cpu.mem.poke(0x100 + i, code[i]);
    }
    cpu.reset();
    Future<void> waitUntil(bool Function() done) async {
      for (var i = 0; i < 300 && !done(); i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 10)),
        );
        await tester.pump();
      }
      expect(done(), isTrue);
    }

    await tester.tap(find.text('Run'));
    await waitUntil(() => touchMachine(tester).cycles > 0);
    final gesture = await tester.startGesture(tester.getCenter(touchSurface()));
    await tester.pump();
    await waitUntil(
      () =>
          touchMachine(tester).mem.peek(0x40000) > 0 &&
          touchMachine(tester).mem.peek(0x40001) > 0,
    );
    final oldX = touchMachine(tester).mem.peek(0x40001);
    await gesture.moveBy(const Offset(50, 0));
    await tester.pump();
    await waitUntil(() => touchMachine(tester).mem.peek(0x40001) > oldX);
    await gesture.up();
    await tester.pump();
    await waitUntil(
      () =>
          touchMachine(tester).mem.peek(0x40000) == 0 &&
          touchMachine(tester).mem.peek(0x40001) == 0,
    );
    await tester.tap(find.text('Pause'));
    await waitUntil(
      () =>
          tester
              .widget<OutlinedButton>(
                find
                    .ancestor(
                      of: find.text('Pause'),
                      matching: find.byType(OutlinedButton),
                    )
                    .first,
              )
              .onPressed ==
          null,
    );
    expect(touchMachine(tester).adc.inputs.take(2), [0, 0]);
    expect(touchMachine(tester).adc.inputs.skip(4).take(2), [0, 0]);
  });

  testWidgets('worker Run keeps controls usable and Reset waits for Pause', (
    tester,
  ) async {
    await tester.pumpWidget(const SimH8App());
    await tester.pumpAndSettle();
    bool paused() =>
        tester
            .widget<OutlinedButton>(
              find
                  .ancestor(
                    of: find.text('Pause'),
                    matching: find.byType(OutlinedButton),
                  )
                  .first,
            )
            .onPressed ==
        null;
    Future<void> waitUntil(bool Function() done) async {
      for (var i = 0; i < 500 && !done(); i++) {
        await tester.runAsync(
          () => Future<void>.delayed(const Duration(milliseconds: 10)),
        );
        await tester.pump();
      }
      expect(done(), isTrue);
    }

    await tester.tap(find.text('Run'));
    await tester.pump();
    expect(paused(), isFalse);
    await waitUntil(() => find.text('SLEEPING').evaluate().isNotEmpty);
    await tester.tap(find.byTooltip("Reset (load reset vector at H'000000)"));
    await waitUntil(paused);
    final row = find
        .ancestor(of: find.text('PC '), matching: find.byType(Row))
        .first;
    expect(
      find.descendant(of: row, matching: find.text("H'000100")),
      findsOneWidget,
    );

    await tester.tap(find.text('Run'));
    await waitUntil(() => find.text('SLEEPING').evaluate().isNotEmpty);
    await tester.tap(find.text('Pause'));
    await waitUntil(paused);
    await tester.pumpAndSettle();
  });

  testWidgets('App builds and shows the register panel', (tester) async {
    await tester.pumpWidget(const SimH8App());
    expect(find.text('H8/3003 Simulator'), findsOneWidget);
    expect(find.text('PC '), findsOneWidget);
    expect(find.text('ER0 '), findsOneWidget);
    expect(find.text('CCR '), findsOneWidget);
  });

  testWidgets('IO pane stays 300 wide in the side-by-side layout', (
    tester,
  ) async {
    // A window far wider than the IO view needs: the pane must not grow
    // with it, leaving the extra room to the other views.
    await tester.binding.setSurfaceSize(const Size(1800, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    await tester.pumpWidget(const SimH8App());
    // Turn on the IO view (its toggle is off by default).
    await tester.tap(find.text('IO'));
    await tester.pumpAndSettle();

    expect(find.text('GPIO'), findsOneWidget);
    expect(tester.getSize(find.byKey(const Key('ioPane'))).width, 300.0);
  });

  group('following the PC in the memory view', () {
    Finder switchFinder() => find.byKey(const Key('followPcSwitch'));

    testWidgets('is on by default, next to Go to', (tester) async {
      await tester.binding.setSurfaceSize(const Size(1400, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(const SimH8App());

      expect(find.text('Follow PC'), findsOneWidget);
      expect(switchFinder(), findsOneWidget);
      expect(tester.widget<Switch>(switchFinder()).value, isTrue);
    });

    testWidgets('can be switched off and back on', (tester) async {
      await tester.binding.setSurfaceSize(const Size(1400, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(const SimH8App());

      await tester.tap(switchFinder());
      await tester.pumpAndSettle();
      expect(tester.widget<Switch>(switchFinder()).value, isFalse);

      await tester.tap(switchFinder());
      await tester.pumpAndSettle();
      expect(tester.widget<Switch>(switchFinder()).value, isTrue);
    });

    testWidgets('with it off, stepping leaves the view where it was', (
      tester,
    ) async {
      await tester.binding.setSurfaceSize(const Size(1400, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(const SimH8App());

      // Park the view a long way from the PC.
      final list = find.byType(Scrollable).first;
      await tester.drag(list, const Offset(0, -4000));
      await tester.pumpAndSettle();
      final parked = tester.widget<Scrollable>(list).controller!.offset;

      await tester.tap(switchFinder());
      await tester.pumpAndSettle();

      await tester.tap(find.text('Step'));
      await tester.pumpAndSettle();
      expect(
        tester.widget<Scrollable>(list).controller!.offset,
        parked,
        reason: 'the view should not chase the PC while pinned',
      );
    });

    testWidgets('with it off, resetting leaves the view where it was', (
      tester,
    ) async {
      await tester.binding.setSurfaceSize(const Size(1400, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(const SimH8App());

      // Park the view a long way from the reset vector's target.
      final list = find.byType(Scrollable).first;
      await tester.drag(list, const Offset(0, -4000));
      await tester.pumpAndSettle();
      final parked = tester.widget<Scrollable>(list).controller!.offset;

      await tester.tap(switchFinder());
      await tester.pumpAndSettle();

      await tester.tap(find.byTooltip("Reset (load reset vector at H'000000)"));
      await tester.pumpAndSettle();
      expect(
        tester.widget<Scrollable>(list).controller!.offset,
        parked,
        reason: 'a reset should not move the view while it is pinned',
      );
    });

    testWidgets('with it on, resetting brings the PC back into view', (
      tester,
    ) async {
      await tester.binding.setSurfaceSize(const Size(1400, 1000));
      addTearDown(() => tester.binding.setSurfaceSize(null));
      await tester.pumpWidget(const SimH8App());

      final list = find.byType(Scrollable).first;
      await tester.drag(list, const Offset(0, -4000));
      await tester.pumpAndSettle();
      final parked = tester.widget<Scrollable>(list).controller!.offset;

      await tester.tap(find.byTooltip("Reset (load reset vector at H'000000)"));
      await tester.pumpAndSettle();
      expect(
        tester.widget<Scrollable>(list).controller!.offset,
        isNot(parked),
        reason: 'following the PC, the view should come back to it',
      );
    });
  });
}
