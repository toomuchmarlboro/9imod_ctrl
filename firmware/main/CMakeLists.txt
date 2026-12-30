idf_component_register(SRCS "main.c" "net_server.c" "net_eth.c" "fin_state.c" "servo_pwm.c"
                       PRIV_REQUIRES esp_eth esp_netif esp_event lwip
                       INCLUDE_DIRS "")
