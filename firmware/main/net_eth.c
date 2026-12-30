/* This file starts the onboard Ethernet port over RMII.
 * The pin numbers below come from an Espressif reference board.
 * Check these pin numbers against this board's schematic if the link does not come up.
 * See docs/net_eth.md for full detail. */
#include "net_eth.h"

#include "esp_eth.h"
#include "esp_eth_phy_ip101.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_check.h"

#define ETH_MDC_GPIO        31
#define ETH_MDIO_GPIO       52
#define ETH_PHY_RST_GPIO    51
#define ETH_PHY_ADDR        1
#define ETH_RMII_CLK_GPIO   50   // PHY drives this; EMAC takes it as input
#define ETH_RMII_TX_EN_GPIO 49
#define ETH_RMII_TXD0_GPIO  34
#define ETH_RMII_TXD1_GPIO  35
#define ETH_RMII_CRS_DV_GPIO 28
#define ETH_RMII_RXD0_GPIO  29
#define ETH_RMII_RXD1_GPIO  30

// Espressif's ESP32-P4-Function-EV-Board RMII pinout for the IP101GRI PHY;
// verify against this board's schematic if link never comes up.

static const uint8_t ETH_STATIC_MAC[6] = { 0x02, 0x00, 0x00, 0x12, 0x34, 0x56 };

static const char *TAG = "net_eth";

static void eth_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_eth_handle_t eth_handle = *(esp_eth_handle_t *)data;
    uint8_t mac_addr[6] = { 0 };

    switch (id) {
    case ETHERNET_EVENT_CONNECTED:
        esp_eth_ioctl(eth_handle, ETH_CMD_G_MAC_ADDR, mac_addr);
        ESP_LOGI(TAG, "link up, MAC %02x:%02x:%02x:%02x:%02x:%02x",
                 mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
        break;
    case ETHERNET_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "link down");
        break;
    default:
        break;
    }
}

esp_err_t net_eth_init(void)
{
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = ETH_PHY_ADDR;
    phy_config.reset_gpio_num = ETH_PHY_RST_GPIO;

    eth_esp32_emac_config_t emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac_config.smi_gpio.mdc_num = ETH_MDC_GPIO;
    emac_config.smi_gpio.mdio_num = ETH_MDIO_GPIO;
    emac_config.interface = EMAC_DATA_INTERFACE_RMII;
    emac_config.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    emac_config.clock_config.rmii.clock_gpio = ETH_RMII_CLK_GPIO;
    emac_config.emac_dataif_gpio.rmii.tx_en_num = ETH_RMII_TX_EN_GPIO;
    emac_config.emac_dataif_gpio.rmii.txd0_num = ETH_RMII_TXD0_GPIO;
    emac_config.emac_dataif_gpio.rmii.txd1_num = ETH_RMII_TXD1_GPIO;
    emac_config.emac_dataif_gpio.rmii.crs_dv_num = ETH_RMII_CRS_DV_GPIO;
    emac_config.emac_dataif_gpio.rmii.rxd0_num = ETH_RMII_RXD0_GPIO;
    emac_config.emac_dataif_gpio.rmii.rxd1_num = ETH_RMII_RXD1_GPIO;

    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac_config, &mac_config);
    ESP_RETURN_ON_FALSE(mac != NULL, ESP_FAIL, TAG, "MAC create failed");

    esp_eth_phy_t *phy = esp_eth_phy_new_ip101(&phy_config);
    ESP_RETURN_ON_FALSE(phy != NULL, ESP_FAIL, TAG, "PHY create failed");

    esp_eth_handle_t eth_handle = NULL;
    esp_eth_config_t config = ETH_DEFAULT_CONFIG(mac, phy);
    ESP_RETURN_ON_ERROR(esp_eth_driver_install(&config, &eth_handle), TAG, "driver install failed");

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif init failed");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "event loop create failed");

    esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *eth_netif = esp_netif_new(&netif_config);
    esp_eth_netif_glue_handle_t glue = esp_eth_new_netif_glue(eth_handle);
    ESP_RETURN_ON_ERROR(esp_netif_attach(eth_netif, glue), TAG, "netif attach failed");

    ESP_RETURN_ON_ERROR(esp_netif_set_mac(eth_netif, (uint8_t *)ETH_STATIC_MAC), TAG, "set MAC failed");

    ESP_RETURN_ON_ERROR(esp_netif_dhcpc_stop(eth_netif), TAG, "dhcpc stop failed");
    esp_netif_ip_info_t ip_info = {
        .ip.addr = ESP_IP4TOADDR(192, 168, 1, 200),
        .netmask.addr = ESP_IP4TOADDR(255, 255, 255, 0),
        .gw.addr = ESP_IP4TOADDR(192, 168, 1, 1),
    };
    ESP_RETURN_ON_ERROR(esp_netif_set_ip_info(eth_netif, &ip_info), TAG, "set IP failed");

    ESP_RETURN_ON_ERROR(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, &eth_event_handler, NULL),
                         TAG, "event handler register failed");

    ESP_RETURN_ON_ERROR(esp_eth_start(eth_handle), TAG, "eth start failed");
    return ESP_OK;
}
