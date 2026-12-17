/// The main sewing motor, and the shaft it turns.
///
/// Everything the firmware does to make the machine sew comes out of ITU
/// channel 4. `main_motor_speed_set` (H'20DA2E) writes the mark:
///
///     if (speed < 0x0A)          GRA4 = 0x2B98;                 // off
///     else if (GRB4 == 0x2B34)   GRA4 = 0x2B34 - (speed-1)*0x2B;
///     else                       GRA4 = 0x0E67 - (speed-1)*0x0E;
///
/// GRB4 is the millisecond -- H'2B34 is 11,060 states, one millisecond at
/// 11.0592 MHz -- so the channel is a one-kilohertz PWM and the on-time is
/// GRB4 minus GRA4. Below a demand of H'0A the mark is parked at H'2B98,
/// past the period, which is the motor off. The demand itself is H'11A84E,
/// copied from SPEED_TARGET (H'FFFEC8), whose range `speed_target_set`
/// gives as H'19 at the slowest that turns the motor at all and H'DC flat
/// out.
///
/// This model therefore reads the duty, and the pin the board's interlock is
/// on -- see [MainMotor.pressed] -- and nothing else. It does not look
/// at MOTOR_MODE or at any other firmware variable: the PWM registers are
/// what the hardware has, and a model that read the firmware's own idea of
/// what it was doing could never disagree with it, which is the only way a
/// model is useful.
///
/// WHAT IT DRIVES
///   * The three shaft sensors, through [NeedleShaft], stepping the code at
///     H'FFFEC0 through [phaseOrder] once a revolution. The firmware never
///     writes that code -- `sew_position_sense` only reads the sensors --
///     so without something turning the shaft every wait on a phase is a
///     wait for ever.
///   * A/D channel 3, the tacho. In MOTOR_MODE 1 `main_motor_service` wants
///     `adc_get_result(3) >= 0x32` or it decides the motor is stalled and
///     brakes to mode 4 after H'1388 milliseconds. That threshold is the
///     only thing the ROM says about this channel's scale, which is why the
///     whole turning range here sits above it -- see [tachoFloor].
///
///
///     Whether it really is the tacho is doubtful. A real machine standing
///     still reads H'AC to H'B0 on channel 3 and H'03 to H'05 on channel 5,
///     and it is channel 5 that MOTOR_MODE 2 waits to see fall below H'16
///     as the shaft slows. The service book gives the board two signals from
///     the motor, "actual value" and "motor current". Until one is measured
///     with the motor turning, channel 3 is left as it was: the only thing
///     the firmware asks of it while sewing is to be over H'32.
///
/// THE BOBBIN WINDER TAKES THE DRIVE
/// On a real artista 180 the winder is driven by the same motor with the
/// handwheel declutched: the motor turns, the needle does not. MOTOR_MODE 5
/// is the winding state and `sew_phase_tick` leaves the phases alone in it.
/// So when [BobbinWinder] says it is engaged the shaft here does not turn,
/// however hard the PWM is driving. That is read off this simulator's own
/// winder switch, not off MOTOR_MODE.
///
/// WHAT IS A CHOICE AND NOT A FACT
/// Three things, all marked where they are defined: how fast a revolution
/// is for a given duty ([maxStitchesPerMinute]), the tacho's scale, and how
/// long a stop takes to make a new press necessary ([MainMotor.restClears]). The ROM fixes none of them. The eight phases are
/// given an eighth of a turn each, which the real ones are only roughly.
/// Everything else here is read off the registers.
library;

import 'needle.dart';

/// The order the three sensors' eight codes come round in.
///
/// MEASURED, for four of them. app_xystitch.c keeps a log of the shaft, and a
/// real machine's, read off it after 312 stitches, has 81 turns in a row in
/// which the codes it records come H'04, H'02, H'03, H'04, and H'01 between
/// H'04 and H'02 both times it was caught. At 230 stitches a minute the
/// steps are 135 ms (H'01 at 77 to 108 of them), 40 ms and 83 ms.
///
/// The other four are fitted in by two things:
///
///   1. **One sensor changes at a time.** An INFERENCE, but the natural one:
///      `sew_position_sense` reads the sensors one after another, so any edge
///      where two change together can be read as a code that is neither, and
///      state H'0D of the module's state machine gives a design up over one
///      wrong H'01.
///   2. **H'05 is immediately before H'01.** `sew_position_sense` times a
///      stitch from the one to the other, comparing the code it is about to
///      write against the one still standing.
///
/// That leaves one order, this one, and everything the ROM does with the
/// codes makes sense on it: the bottom of the stroke is H'01 H'00 H'02 and the
/// top H'06 H'04, with H'05 on the way down and H'03 H'07 on the way up. The
/// embroidery plans a move at H'05, the needle going in, makes it at H'03 or
/// H'07, the needle coming out, and for a long jump stands at H'04, the top.
///
/// UNTIL THE LOG WAS READ this was H'06 H'04 H'07 H'03 H'05 H'01 H'02 H'00,
/// worked out from what the ROM waits for. Two things it was made to satisfy
/// turn out not to hold: that a code `main_motor_service` arms on is next to
/// the one it fires on (H'00 is between H'01 and H'02), and that codes whose
/// phase bodies do the same are next to each other (H'03 and H'05, where only
/// the thread tension may move, are either side of the bottom of the stroke).
/// On it the needle went in 3/8 of a turn after the hoop set off; it is 5/8.
const List<int> defaultPhaseOrder = [
  0x06, 0x04, //       the top: hook width and the needle's sideways position
  0x05, //             going down: nothing but the thread tension
  0x01, 0x00, 0x02, // the bottom: hook position and the feed
  0x03, //             coming up: nothing but the thread tension
  0x07, //             and the needle's sideways position again
];

/// Stitches a minute at the fastest the firmware will ask for, demand H'DC.
///
/// A CHOICE, not a fact: the ROM has no idea how fast its motor actually
/// turns, and nothing in it could tell us. The artista 180's own published
/// maximum is a thousand stitches a minute, which is what this is. A real
/// machine was then measured at 232 for a demand of H'34 and 250 for H'38;
/// this gives 233 and 251.
const double maxStitchesPerMinute = 1000;

/// The lowest demand `main_motor_speed_set` treats as the motor on.
const int demandOff = 0x0A;

/// What the tacho reads at the slowest the shaft turns at all.
///
/// A CHOICE in its value, but not in its shape. `main_motor_service` in
/// MOTOR_MODE 1 reads channel 3 and takes anything from H'32 up as "still
/// turning"; below that it counts to H'1388 milliseconds and brakes. That
/// one threshold is everything the ROM says about this channel, so the
/// model puts its whole turning range above it rather than inventing a
/// calibration the firmware could then disagree with.
const int tachoFloor = 0x40;

/// What channel 3 reads with the motor still. MEASURED, on a real machine
/// standing idle: H'AC to H'B0. It was nought here until then, and the
/// firmware took every pause of more than five seconds for a stall.
const int restReading = 0xB0;

/// The sewing motor and the shaft it turns.
class MainMotor {
  /// ITU channel 4, the PWM.
  static const int pwmChannel = 4;

  /// A/D channel 3, the tacho.
  static const int tachoChannel = 3;

  /// The millisecond period `main_motor_speed_set` works back from, and the
  /// mark it parks past it to mean off.
  static const int sewingPeriod = 0x2B34;
  static const int markOff = 0x2B98;

  /// The order the eight codes come round in. Settable so that the
  /// derivation in [defaultPhaseOrder] can be re-run, or a different disc
  /// tried, without touching the code.
  List<int> phaseOrder = List.of(defaultPhaseOrder);

  /// Where in [phaseOrder] the shaft is standing.
  int phase = 0;

  /// Reads the PWM's mark and period, and whether its channel is running.
  /// Set on attach.
  int Function()? readMark;
  int Function()? readPeriod;
  bool Function()? readRunning;

  /// Puts the three shaft sensors at a code. Set on attach.
  void Function(int code)? driveCode;

  /// Drives an A/D channel to an eight-bit reading. Set on attach.
  void Function(int channel, int value)? holdChannel;

  /// Whether the bobbin winder has taken the drive. Set on attach; a null
  /// answer is taken as "no winder, so the shaft gets it".
  bool Function()? winderHasDrive;

  /// The level of the line the foot control and the reverse button share, P4
  /// bit 5, or null when nothing models it. Set on attach.
  ///
  /// THE INTERLOCK. The board lets this motor run only if somebody is
  /// pressing one of the two at the pulse `motor_brake_pulse` gives on P6
  /// bit 2, which it does as the motor starts and again as it stops. Once
  /// let, the motor runs on with nothing pressed. The service book's block
  /// diagram has a "Watch-dog for safety during embroidering".
  ///
  /// Three jobs on the real machine say so, sewing runs of 41 stitches with
  /// a stop between them:
  ///
  ///   * started after the button had been let go, the motor never turned;
  ///   * with the pedal held it sewed run after run; the pedal was let go
  ///     during the third, which was finished, and the fourth never started;
  ///   * started with the button and stopped WITHOUT the pulse, it still did
  ///     not start again with nothing pressed.
  ///
  /// So something about a stop takes the permission away besides the pulse.
  /// A fourth job says it is not the brake either. V5.02 rested the motor
  /// between runs with no brake and no pulse, only the speed at nought, and
  /// gave the speed back 654 ms later: the motor did not turn, not once in
  /// five, until it was started with the button held.
  ///
  /// Nor can it be the standing still by itself. For a long jump the machine's
  /// own firmware puts the speed to nought, in states H'0F to H'11 of the
  /// module's state machine, for as long as the hoop travels -- a second for
  /// 38 mm -- and goes on with nobody pressing anything and no way to ask.
  ///
  /// What the two rests do not share is P4 bit 1, which follows bit 5 of
  /// H'FFFEC1 and seems to be what lets go of the thread tension. The log of
  /// that fourth job has it up at the resume and down whenever the motor
  /// turned; it was up between the runs of the first three; and the machine's
  /// own firmware takes it down before it rests for a jump, and puts it up at
  /// a change of colour, after which a press is wanted.
  ///
  /// SO THIS IS A FIT AND NOT AN EXPLANATION: here the permission goes when
  /// the motor stands for [restClears] with either pin up, the brake or that
  /// one. INFERENCES besides are that the line is looked at only at the pulse
  /// and on its rising edge.
  bool? Function()? pressed;

  /// Port 6's data register, and the bit the pulse comes on.
  static const int interlockDr = 0xFFFFCB;
  static const int interlockBit = 2;

  /// Whether the interlock lets the motor run. Means nothing while [pressed]
  /// answers null.
  bool allowed = false;

  bool _pulseLow = false;

  /// Whether P4 bit 0, the brake, or bit 1 is up. Set on attach.
  bool Function()? letGo;

  /// How long that takes to end the interlock's permission, in seconds. A
  /// CHOICE, between the few milliseconds of brake in a stop that still has to
  /// find the top and the half second between two runs.
  static const double restClears = 0.05;

  int? _letGoSince;

  /// Port 6 has been written. True when that moved the interlock's bit.
  bool portWritten(int value) {
    final low = (value >> interlockBit) & 1 == 0;
    if (low == _pulseLow) return false;
    if (!low) allowed = pressed?.call() ?? false;
    _pulseLow = low;
    return true;
  }

  bool get _heldOff => !allowed && pressed?.call() != null;

  /// Revolutions completed since the last [resetCount] -- one revolution is
  /// one stitch.
  int stitches = 0;

  /// How far through the current phase the shaft is, 0 to 1. Kept so that a
  /// slow shaft advances smoothly rather than in whole phases.
  double _within = 0;

  /// The cycle count the last [tick] was given. [tick] takes a running
  /// total, as [Itu.tick] does, so this is the baseline the next interval
  /// is measured from.
  int _lastCycles = 0;

  int? _pwmMark, _pwmPeriod;
  double _pwmDuty = 0;
  int _pwmDemand = 0;
  double? _tachoDuty, _rateDuty, _rateHz;
  int _tachoValue = 0;
  double _rateValue = 0;

  /// The demand recovered from the PWM on the last tick, H'00 when off.
  int demand = 0;

  /// What the shaft is doing, in stitches a minute. Zero when it is still.
  double get stitchesPerMinute =>
      demand < demandOff ? 0 : maxStitchesPerMinute * duty / _fullDuty;

  /// The duty the PWM is running at, 0 to 1.
  double duty = 0;

  /// The duty at demand H'DC, which is what [maxStitchesPerMinute] is the
  /// speed of: (0xDC - 1) * 0x2B out of the H'2B34 period.
  static final double _fullDuty = (0xDC - 1) * 0x2B / sewingPeriod;

  /// True when the shaft is turning -- the PWM is on, the winder has not
  /// taken the drive and the interlock lets it.
  bool get turning =>
      demand >= demandOff && !(winderHasDrive?.call() ?? false) && !_heldOff;

  /// True when the firmware is driving the motor and the interlock is all
  /// that stops it.
  bool get refused =>
      demand >= demandOff && !(winderHasDrive?.call() ?? false) && _heldOff;

  /// The code of the phase the shaft is in.
  int get code => phaseOrder[phase % phaseOrder.length];

  /// Puts the shaft back at the start of its order and forgets the count.
  /// Not called on a CPU reset: resetting the processor does not move a
  /// shaft.
  void resetCount() => stitches = 0;

  /// Reads the PWM and advances the shaft to [cycles].
  ///
  /// Takes a running total rather than an interval, like the ITU. An
  /// interval that spans a stretch where the motor was off is simply not
  /// counted: the baseline moves on either way, so a long idle cannot come
  /// back as a sudden lurch the first time the motor starts.
  void tick(int cycles) {
    final elapsed = cycles - _lastCycles;
    _lastCycles = cycles;

    final mark = readMark?.call() ?? markOff;
    final period = readPeriod?.call() ?? sewingPeriod;
    final running = readRunning?.call() ?? false;

    if (!running || period <= 0 || mark >= period) {
      if (letGo?.call() ?? false) {
        final since = _letGoSince ??= cycles;
        // A reset puts the count back to nought.
        if (cycles < since) _letGoSince = cycles;
        if (cycles - since > cpuHz * restClears) allowed = false;
      } else {
        _letGoSince = null;
      }
      duty = 0;
      demand = 0;
      holdChannel?.call(tachoChannel, restReading);
      return;
    }

    _letGoSince = null;

    if (_pwmMark != mark || _pwmPeriod != period) {
      _pwmDuty = (period - mark) / period;
      // The two scales are the periods main_motor_speed_set works back from.
      final step = period == sewingPeriod ? 0x2B : 0x0E;
      _pwmDemand = ((period - mark) / step).round() + 1;
      _pwmMark = mark;
      _pwmPeriod = period;
    }
    duty = _pwmDuty;
    demand = _pwmDemand;

    if (!turning) {
      // The winder has the drive: the motor turns, the shaft does not, and
      // the tacho still reads the motor. Or the interlock has it, and the
      // motor does not turn either.
      holdChannel?.call(tachoChannel, refused ? restReading : _tacho());
      return;
    }

    holdChannel?.call(tachoChannel, _tacho());

    if (elapsed <= 0) return;

    // One revolution is one stitch, and the order has eight phases in it.
    final cyclesPerStitch = _cyclesPerStitch;
    if (cyclesPerStitch <= 0) return;
    final phases = phaseOrder.length;
    final advance = elapsed / cyclesPerStitch * phases;

    _within += advance;
    while (_within >= 1) {
      _within -= 1;
      phase++;
      if (phase >= phases) {
        phase = 0;
        stitches++;
      }
    }
    driveCode?.call(code);
  }

  /// States per revolution at the current duty.
  double get _cyclesPerStitch {
    if (demand < demandOff) return 0;
    if (_rateDuty != duty || _rateHz != cpuHz) {
      final spm = stitchesPerMinute;
      _rateValue = spm <= 0 ? 0 : cpuHz * 60 / spm;
      _rateDuty = duty;
      _rateHz = cpuHz;
    }
    return _rateValue;
  }

  /// The clock the shaft's speed is reckoned against. The artista 180 runs
  /// at 11.0592 MHz, which is also what the GRB4 period of H'2B34 is a
  /// millisecond of.
  double cpuHz = 11059200;

  /// The tacho reading for the current duty: the whole turning range above
  /// the firmware's own H'32 threshold. See [tachoFloor].
  int _tacho() {
    if (_tachoDuty != duty) {
      final frac = (duty / _fullDuty).clamp(0.0, 1.0);
      _tachoValue =
          (tachoFloor + (0xFF - tachoFloor) * frac).round().clamp(0, 0xFF);
      _tachoDuty = duty;
    }
    return _tachoValue;
  }

  /// Drives the sensors and the tacho to match where the shaft is standing.
  /// Called once on attach so the firmware's bring-up sees a real shaft.
  void apply() {
    driveCode?.call(code);
    holdChannel?.call(tachoChannel, turning ? _tacho() : restReading);
  }

  /// Puts the shaft at the phase whose code is [c], if the order has one.
  /// Used by the manual needle control so that turning the handwheel and
  /// then starting the motor carries on from where the needle was left.
  bool seekCode(int c) {
    final i = phaseOrder.indexOf(c);
    if (i < 0) return false;
    phase = i;
    _within = 0;
    return true;
  }
}

/// The codes the shaft order must contain, which is all eight of them. Kept
/// here rather than in a test so that a hand-set [MainMotor.phaseOrder] can
/// be checked against it.
bool isCompleteOrder(List<int> order) {
  if (order.length != 8) return false;
  return Set<int>.of(order).length == 8 &&
      order.every((c) => c >= 0 && c <= 7);
}

/// Whether [order], read as a cycle, is one the real machine's log and the
/// firmware allow: what is set out on [defaultPhaseOrder], written down so
/// that both the model and its test can ask.
bool keepsMeasuredOrder(List<int> order) {
  if (!isCompleteOrder(order)) return false;
  final n = order.length;
  // What was logged, from one H'04 to the next.
  final from4 = [for (var i = 0; i < n; i++) order[(order.indexOf(4) + i) % n]];
  if (from4.where(const {4, 1, 2, 3}.contains).join() != '4123') return false;
  // The stitch capture: H'05 then H'01, nothing in between.
  if ((order.indexOf(0x05) + 1) % n != order.indexOf(0x01)) return false;
  // One sensor at a time.
  for (var i = 0; i < n; i++) {
    final changed = order[i] ^ order[(i + 1) % n];
    if (changed & (changed - 1) != 0) return false;
  }
  return true;
}
