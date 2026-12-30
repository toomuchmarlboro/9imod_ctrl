# fin_state

Files: `firmware/main/fin_state.h`, `firmware/main/fin_state.c`

## Purpose

Owns the shared data for all 4 fins (armed flag, target angle, current
angle, trim, speed, last pulse width) and the one mutex that protects it.
This is the only place that touches that data — `net_server` and `main`
only call the functions declared in `fin_state.h`.

## Why a mutex here

The control task (core0) and the net server task (core1) run at the same
time on different cores. The net task writes commands (ARM/OFF/A/V/T)
whenever a client sends them; the control task reads and advances that
same data every 20 ms. Without a mutex, a write from core1 could be torn
in half by a read from core0 (e.g. one task sees a new `target_deg` but
the old `armed` flag), producing a one-tick glitch. The mutex makes each
getter/setter and each `fin_tick_ms()` pass atomic with respect to the
others.

## Functions

- `fin_state_init(void)` — creates the mutex. Call once from `app_main`,
  before either task starts.
- `fin_arm(n)` / `fin_off(n)` — arm/disarm fin `n`. Arming resets its
  target and current angle to 0 (servo snaps to centre). Disarming also
  zeroes the PWM pulse immediately (calls `servo_pwm_set_pulse(n, 0)`
  outside the lock, since that's a hardware register write, not shared
  state).
- `fin_set_target_deg/speed_dps/trim_deg(n, x)` — setters, each clamping
  `x` to that field's safe range. `fin_set_target_deg` is a no-op if fin
  `n` isn't armed (matches the original single-fin behavior: you can't
  move an unarmed fin).
- `fin_touch_link(void)` — resets the shared link-quiet timer. Called by
  `net_server` on every line it recognizes, including `PING`.
- `fin_tick_ms(int loop_ms)` — the per-frame update, called once per
  control-loop iteration (every `loop_ms`, currently 20):
  1. Advances the quiet-timer; if it exceeds `LINK_TIMEOUT_MS` (1000 ms),
     zeroes every fin's target (fail-safe: lost link -> fins return to 0).
  2. For each armed fin, steps `fin_deg` toward `target_deg` at no more
     than `speed_dps` degrees/second, computes the pulse width in
     microseconds from `fin_deg + trim_deg`, and calls
     `servo_pwm_set_pulse()`.
  All state reads/writes happen under the lock; the actual
  `servo_pwm_set_pulse()` calls happen just after, outside the lock, since
  they don't touch shared state.
- `fin_status_line(char *out, int cap)` — formats the telemetry line sent
  to the network client: `S,n,armed,target,current,pulse` per fin,
  joined with `;`, newline-terminated. Returns the string length.

## Units and ranges

- Angles in degrees, pulse widths in microseconds (`CENTER_US` = 1500,
  `US_PER_DEG` = 11.11, i.e. 2000 us of travel over 180 degrees).
- `MAX_FIN_DEG` = 15, `MAX_TRIM_DEG` = 10, speed 5-120 deg/s. These bounds
  exist to protect the physical fin linkage, not the electronics — change
  them only with the mechanical limits in mind.
