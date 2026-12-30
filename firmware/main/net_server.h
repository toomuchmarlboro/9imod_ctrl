#pragma once

#define NET_SERVER_PORT 3333

/* This file runs the TCP command server.
 * It accepts one client at a time. It reads fin commands from the client.
 * It sends fin status to the client, 10 times per second.
 * Run this task on core1. See docs/net_server.md for full detail. */
void net_server_task(void *arg);
