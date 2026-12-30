#pragma once

#include "esp_err.h"

/* This file starts the onboard Ethernet port.
 * It uses the IP101GRI PHY chip over RMII.
 * It sets a fixed IP address. It does not use DHCP.
 * See docs/net_eth.md for full detail, including the pin map. */
esp_err_t net_eth_init(void);
