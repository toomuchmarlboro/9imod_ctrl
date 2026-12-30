# net_eth

Files: `firmware/main/net_eth.h`, `firmware/main/net_eth.c`

## Purpose

Brings up the onboard Ethernet port: EMAC (on-chip MAC) + IP101GRI (PHY
chip) over RMII, with a static IP (no DHCP, no router needed) and a
fixed, locally-administered MAC address.

## Hardware: RMII pin mapping

```
MDC            GPIO31
MDIO           GPIO52
PHY reset      GPIO51
PHY address    1
RMII clock     GPIO50 (input — the PHY drives this, EMAC just listens)
RMII TX_EN     GPIO49
RMII TXD0      GPIO34
RMII TXD1      GPIO35
RMII CRS_DV    GPIO28
RMII RXD0      GPIO29
RMII RXD1      GPIO30
```

These are Espressif's reference pin assignment for the IP101GRI on the
ESP32-P4 (from `examples/ethernet/iperf/sdkconfig.ci.default_ip101_esp32p4`
in ESP-IDF), used here because the board (ESP32-P4-ETH, confirmed
IP101GRI) is very likely a clone of that reference design. **Not yet
verified against this specific board's schematic.** If the link never
comes up (no `"link up"` log line after flashing), check these against
the board's actual wiring before suspecting the software.

On ESP32-P4, EMAC signals route through the GPIO matrix (not fixed
silicon pins), so these numbers are a board design choice, not a chip
constraint — a different board could use entirely different GPIOs.

## Network config

- Static IP: `192.168.1.200`, netmask `255.255.255.0`, gateway
  `192.168.1.1`. DHCP client is explicitly stopped
  (`esp_netif_dhcpc_stop`) before the static IP is applied.
- MAC address: `02:00:00:12:34:56` — the `02` first byte has the
  locally-administered bit set, so it's guaranteed not to collide with
  any real vendor-assigned hardware MAC on the same network.
- To change either, edit the constants at the top of `net_eth.c`
  (`ETH_STATIC_MAC`) and the `ip_info` struct in `net_eth_init()`.

## What net_eth_init() does, in order

1. Builds MAC/PHY config structs (`eth_mac_config_t`, `eth_phy_config_t`,
   `eth_esp32_emac_config_t`) with the pin numbers above.
2. Creates the MAC (`esp_eth_mac_new_esp32`) and PHY
   (`esp_eth_phy_new_ip101`) driver instances, then the combined Ethernet
   driver (`esp_eth_driver_install`).
3. Initializes the TCP/IP stack (`esp_netif_init`) and the default event
   loop (needed for link-up/link-down notifications).
4. Creates an `esp_netif` instance and attaches the Ethernet driver to
   it (`esp_netif_attach`) — this is what lets lwIP's IP stack send and
   receive over the physical link.
5. Overrides the MAC address and static IP (steps above).
6. Registers `eth_event_handler` for link up/down logging.
7. Starts the driver (`esp_eth_start`) — from this point the PHY
   auto-negotiates and the link comes up on its own.

## Dependency note

The IP101 PHY driver (`esp_eth_phy_new_ip101`) isn't part of core
ESP-IDF v6.x anymore — it's a managed component, declared in
`firmware/main/idf_component.yml` (`espressif/ip101`) and fetched
automatically into `firmware/managed_components/` on first configure
(needs network access once; after that it's cached locally).
