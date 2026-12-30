# main

File: `firmware/main/main.c`

## Purpose

Wires the other modules together and defines the two-core split: the PWM
control loop runs on core0, the Ethernet/TCP server runs on core1, so a
slow or stalled network client can never delay a servo update.

## Startup sequence (app_main)

1. `fin_state_init()` — creates the shared-state mutex (must exist before
   either task below can touch fin state).
2. `servo_pwm_init()` — brings up MCPWM0 and routes GPIO20-23; all 4
   channels start at 0 us (disarmed).
3. `net_eth_init()` — brings up Ethernet with a static IP; wrapped in
   `ESP_ERROR_CHECK`, so a hardware/driver failure here reboots the board
   rather than running half-initialized.
4. Creates `control_task` pinned to core 0.
5. Creates `net_server_task` (from `net_server.c`) pinned to core 1.

## control_task

A tight loop: call `fin_tick_ms(LOOP_MS)` (see `fin_state.md`), then
`vTaskDelayUntil` to the next `LOOP_MS` (20 ms) boundary. `vTaskDelayUntil`
is used instead of `vTaskDelay` so the 50 Hz-aligned 20 ms cadence doesn't
drift from the task's own execution time.

## Why this split exists

Originally both PWM control and serial I/O ran in one task on one core.
Moving to Ethernet introduced a TCP stack and a socket-handling task whose
timing (accept/recv/send latency, lwIP internals) is not time-critical.
Dual-core FreeRTOS SMP lets that run on core1 without any chance of it
delaying the core0 PWM loop, since they're genuinely concurrent, not just
time-sliced on one core. The tradeoff: any data both tasks touch (all of
`fin_state`) must be mutex-protected — see `fin_state.md` for why and how.
