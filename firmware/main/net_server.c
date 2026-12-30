/* This file runs the TCP command server on port 3333.
 * It reads fin commands from one client. It sends fin status to the client.
 * See docs/net_server.md for the wire protocol. */
#include "net_server.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "esp_log.h"

#include "fin_state.h"

static const char *TAG = "net_server";

typedef struct {
    char text[32];
    int len;
    bool too_long;
} line_t;

static void handle_line(const char *s)
{
    int n;
    float x;

    if (sscanf(s, "ARM %d", &n) == 1 && n >= 0 && n < NUM_SERVOS) {
        fin_arm(n);
    } else if (sscanf(s, "OFF %d", &n) == 1 && n >= 0 && n < NUM_SERVOS) {
        fin_off(n);
    } else if (sscanf(s, "A %d %f", &n, &x) == 2 && n >= 0 && n < NUM_SERVOS && isfinite(x)) {
        fin_set_target_deg(n, x);
    } else if (sscanf(s, "V %d %f", &n, &x) == 2 && n >= 0 && n < NUM_SERVOS && isfinite(x)) {
        fin_set_speed_dps(n, x);
    } else if (sscanf(s, "T %d %f", &n, &x) == 2 && n >= 0 && n < NUM_SERVOS && isfinite(x)) {
        fin_set_trim_deg(n, x);
    } else if (strcmp(s, "PING") != 0) {
        return;     // unknown text does not count as a live link
    }
    fin_touch_link();
}

static void feed(line_t *l, const uint8_t *data, int n)
{
    for (int i = 0; i < n; i++) {
        char c = (char)data[i];
        if (c == '\n' || c == '\r') {
            l->text[l->len] = '\0';
            if (l->len > 0 && !l->too_long) {
                handle_line(l->text);
            }
            l->len = 0;
            l->too_long = false;
        } else if (l->len < (int)sizeof(l->text) - 1) {
            l->text[l->len++] = c;
        } else {
            l->too_long = true;
        }
    }
}

static void serve_client(int sock)
{
    struct timeval rcv_timeout = { .tv_sec = 0, .tv_usec = 20000 };   // 20 ms
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rcv_timeout, sizeof(rcv_timeout));

    line_t line = { 0 };
    uint8_t buf[64];
    char out[192];
    TickType_t last_status = xTaskGetTickCount();

    while (1) {
        int n = recv(sock, buf, sizeof(buf), 0);
        if (n > 0) {
            feed(&line, buf, n);
        } else if (n == 0) {
            break;                      // client closed the connection
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            break;                      // real socket error
        }

        if (xTaskGetTickCount() - last_status >= pdMS_TO_TICKS(100)) {
            last_status = xTaskGetTickCount();
            int len = fin_status_line(out, sizeof(out));
            if (send(sock, out, len, 0) < 0) {
                break;
            }
        }
    }
}

void net_server_task(void *arg)
{
    int listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_sock < 0) {
        ESP_LOGE(TAG, "socket() failed: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    int reuse = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons(NET_SERVER_PORT),
    };
    if (bind(listen_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        listen(listen_sock, 1) != 0) {
        ESP_LOGE(TAG, "bind/listen failed: errno %d", errno);
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "listening on TCP port %d", NET_SERVER_PORT);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client_sock < 0) {
            continue;
        }
        ESP_LOGI(TAG, "client connected");
        serve_client(client_sock);
        ESP_LOGI(TAG, "client disconnected");
        close(client_sock);
    }
}
