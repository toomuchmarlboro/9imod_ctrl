/* Four-fin control over Ethernet for ESP32-P4, ESP-IDF v6.x
 *
 * TCP, port 3333, one client, one command per line:
 *   ARM n       start servo pulses on fin n (0-3); it snaps to centre
 *   OFF n       stop servo pulses on fin n
 *   A n 5.0     fin n angle in degrees
 *   V n 30      fin n speed in degrees per second
 *   T n 1.5     fin n trim in degrees
 *   PING        "I am still here" (keeps the whole link alive)
 * Reply, 10 times per second, one group per fin:
 *   S,n,armed,target_deg,current_deg,pulse_us;...
 *
 * If the link goes quiet for 1 second, every fin's target returns to 0.
 *
 * Core split: the PWM control loop runs on core0, the Ethernet/TCP
 * server on core1, so a slow network peer can never stall the servos.
 *
 * See docs/main.md for full detail.
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"

#include "servo_pwm.h"
#include "fin_state.h"
#include "net_eth.h"
#include "net_server.h"

#define LOOP_MS 20

static void control_task(void *arg)
{
    TickType_t wake = xTaskGetTickCount();
    while (1) {
        fin_tick_ms(LOOP_MS);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(LOOP_MS));
    }
}

void app_main(void)
{
    fin_state_init();
    servo_pwm_init();
    ESP_ERROR_CHECK(net_eth_init());

    xTaskCreatePinnedToCore(control_task, "fin_ctl", 4096, NULL, 5, NULL, 0);
    xTaskCreatePinnedToCore(net_server_task, "net_srv", 4096, NULL, 5, NULL, 1);
}
