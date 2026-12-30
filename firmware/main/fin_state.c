/* This file holds the state of all 4 fins, under one mutex.
 * Two tasks use this state: the control task and the net task.
 * See docs/fin_state.md for why this file uses a mutex. */
#include "fin_state.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define CENTER_US       1500     // pulse for the servo's middle position
#define US_PER_DEG      11.11f   // 2000 us / 180 degrees
#define MAX_FIN_DEG     15.0f
#define MAX_TRIM_DEG    10.0f
#define MIN_SPEED_DPS   5.0f
#define MAX_SPEED_DPS   120.0f
#define LINK_TIMEOUT_MS 1000

static bool armed[NUM_SERVOS];
static float target_deg[NUM_SERVOS];
static float fin_deg[NUM_SERVOS];
static float trim_deg[NUM_SERVOS];
static float speed_dps[NUM_SERVOS] = { 30.0f, 30.0f, 30.0f, 30.0f };
static int pulse_us[NUM_SERVOS];
static int quiet_ms = 0;

static SemaphoreHandle_t lock;

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

void fin_state_init(void)
{
    lock = xSemaphoreCreateMutex();
}

void fin_arm(int n)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (!armed[n]) {
        target_deg[n] = 0.0f;
        fin_deg[n] = 0.0f;
        armed[n] = true;
    }
    xSemaphoreGive(lock);
}

void fin_off(int n)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    armed[n] = false;
    target_deg[n] = 0.0f;
    fin_deg[n] = 0.0f;
    pulse_us[n] = 0;
    xSemaphoreGive(lock);
    servo_pwm_set_pulse(n, 0);
}

void fin_set_target_deg(int n, float deg)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (armed[n]) {
        target_deg[n] = clampf(deg, -MAX_FIN_DEG, MAX_FIN_DEG);
    }
    xSemaphoreGive(lock);
}

void fin_set_speed_dps(int n, float dps)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    speed_dps[n] = clampf(dps, MIN_SPEED_DPS, MAX_SPEED_DPS);
    xSemaphoreGive(lock);
}

void fin_set_trim_deg(int n, float deg)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    trim_deg[n] = clampf(deg, -MAX_TRIM_DEG, MAX_TRIM_DEG);
    xSemaphoreGive(lock);
}

void fin_touch_link(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    quiet_ms = 0;
    xSemaphoreGive(lock);
}

void fin_tick_ms(int loop_ms)
{
    int us[NUM_SERVOS];
    bool do_set[NUM_SERVOS];

    xSemaphoreTake(lock, portMAX_DELAY);
    quiet_ms += loop_ms;
    if (quiet_ms > LINK_TIMEOUT_MS) {
        quiet_ms = LINK_TIMEOUT_MS + 1;
        for (int n = 0; n < NUM_SERVOS; n++) {
            target_deg[n] = 0.0f;
        }
    }
    for (int n = 0; n < NUM_SERVOS; n++) {
        do_set[n] = armed[n];
        if (armed[n]) {
            float step = speed_dps[n] * loop_ms / 1000.0f;
            fin_deg[n] += clampf(target_deg[n] - fin_deg[n], -step, step);
            us[n] = (int)lroundf(CENTER_US + (fin_deg[n] + trim_deg[n]) * US_PER_DEG);
            pulse_us[n] = us[n];
        }
    }
    xSemaphoreGive(lock);

    for (int n = 0; n < NUM_SERVOS; n++) {
        if (do_set[n]) {
            servo_pwm_set_pulse(n, us[n]);
        }
    }
}

int fin_status_line(char *out, int cap)
{
    int len = 0;

    xSemaphoreTake(lock, portMAX_DELAY);
    for (int n = 0; n < NUM_SERVOS; n++) {
        len += snprintf(out + len, cap - len, "%sS,%d,%d,%.1f,%.1f,%d",
                         n == 0 ? "" : ";", n, armed[n], target_deg[n], fin_deg[n], pulse_us[n]);
    }
    xSemaphoreGive(lock);
    len += snprintf(out + len, cap - len, "\n");
    return len;
}
