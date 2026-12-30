#pragma once

#include "servo_pwm.h"   // NUM_SERVOS

/* This file holds the state of all 4 fins. One mutex protects this state.
 * The net task (core1) writes commands to this state.
 * The control task (core0) calls fin_tick_ms() to read and update this state.
 * See docs/fin_state.md for full detail. */

void fin_state_init(void);

void fin_arm(int n);
void fin_off(int n);
void fin_set_target_deg(int n, float deg);
void fin_set_speed_dps(int n, float dps);
void fin_set_trim_deg(int n, float deg);
void fin_touch_link(void);      // call on any recognized command, incl. PING

/* Advances all fins by one control step and drives the PWM. Call every
 * loop_ms from the control task. */
void fin_tick_ms(int loop_ms);

/* Builds "S,n,armed,target,current,pulse;..." for all fins into out,
 * NUL-terminated. Returns the string length (not counting the NUL). */
int fin_status_line(char *out, int cap);
