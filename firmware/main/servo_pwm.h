#pragma once

/* This file controls 4 servo PWM outputs.
 * It uses the MCPWM0 peripheral. It writes the hardware registers directly.
 * It does not use the esp_driver_mcpwm driver.
 * See docs/servo_pwm.md for full detail. */

#define NUM_SERVOS      4
#define SERVO_PERIOD_US 20000    // 50 Hz frame shared by all 4 channels

/* Brings up MCPWM0 (raw register access, no esp_driver_mcpwm) and routes
 * channels 0-3 onto GPIO20-23. Must run before servo_pwm_set_pulse(). */
void servo_pwm_init(void);

/* Sets channel ch's (0-3) high time within the 20 ms frame, in microseconds. */
void servo_pwm_set_pulse(int ch, int us);
