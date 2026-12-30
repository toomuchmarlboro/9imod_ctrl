# servo_pwm

Files: `firmware/main/servo_pwm.h`, `firmware/main/servo_pwm.c`

## Purpose

Drives 4 independent servo PWM outputs on the ESP32-P4's MCPWM0 peripheral,
using direct register writes (no `esp_driver_mcpwm`). Replaces the earlier
LEDC-based implementation to leave LEDC free for other uses.

## Hardware mapping

| Channel | GPIO | Timer | Operator | Generator | Comparator |
|---------|------|-------|----------|-----------|------------|
| 0       | 20   | 0     | 0        | A         | 0 (TEA)    |
| 1       | 21   | 0     | 0        | B         | 1 (TEB)    |
| 2       | 22   | 1     | 1        | A         | 0 (TEA)    |
| 3       | 23   | 1     | 1        | B         | 1 (TEB)    |

Timer0 drives channels 0-1, timer1 drives channels 2-3. Within one timer,
the two channels share the same 50 Hz frame but have independent pulse
widths, because each generator (A/B) reacts to its own comparator.

## Clock plan

- Group clock: 40 MHz XTAL / 40 = 1 MHz (`reg_mcpwm0_clk_div_num = 39`).
- Timer prescale: 1 (no further division).
- 1 MHz tick means 1 tick = 1 microsecond, so `SERVO_PERIOD_US` (20000)
  is both the frame period in microseconds and the timer's period in
  ticks, and the compare value written by `servo_pwm_set_pulse()` is the
  pulse width in microseconds directly — no unit conversion needed.

## PWM waveform

Each generator is configured: force HIGH at TEZ (timer reaches zero, start
of frame), force LOW at its own TEA/TEB (timer reaches the compare value).
This gives a single leading-edge pulse per frame, matching standard RC
servo signaling (pulse width encodes position, frame period is fixed).

## Functions

- `servo_pwm_init(void)` — one-time setup: enables the MCPWM0 bus/function
  clock via `HP_SYS_CLKRST`, configures both timers and both operators,
  sets each generator's actions, and routes each channel's GPIO through
  the GPIO matrix (`IO_MUX` + `GPIO.func_out_sel_cfg`) to the correct
  MCPWM output signal (`PWM0_CHn_A/B_PAD_OUT_IDX`). All channels start at
  0 us (no pulses) until the caller arms them.
- `servo_pwm_set_pulse(int ch, int us)` — writes the compare register for
  channel `ch` directly; takes effect immediately (update method is set
  to "immediate", not "on next frame"), so there is no shadow-register
  latency to account for.

## Why raw MMIO instead of the esp_driver_mcpwm

Chosen deliberately (not a limitation): fewer abstraction layers, and it
keeps the implementation style consistent with the rest of this firmware,
which favors direct register access over driver components where the
register set is small enough to manage by hand. MCPWM's register set
(timers, operators, comparators, generators) is larger than LEDC's but
still tractable; see `soc/mcpwm_struct.h` and
`esp_hal_mcpwm/esp32p4/include/hal/mcpwm_ll.h` for the register layout
this code was derived from.

## Changing GPIO assignment

Edit `SERVO_GPIO[]` and `SERVO_OUT_SIG[]` in `servo_pwm.c` together — the
signal index at position `ch` must match the GPIO at position `ch`, per
the table above. Valid alternative GPIOs must be in the digital IO pad
range (not GPIO0-15, which are LP/analog pads) and not already used by
flash/PSRAM or the console UART/USB.
