idf_component_register(
    SRCS "cloud_firebase.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi esp_netif esp_event esp_http_client esp_timer mbedtls json lwip ble_prov
    PRIV_REQUIRES control_system dfplayer rc522
)
