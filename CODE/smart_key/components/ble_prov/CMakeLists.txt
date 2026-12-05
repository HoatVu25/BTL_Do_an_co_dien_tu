idf_component_register(
    SRCS "ble_prov.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES bt json nvs_flash esp_timer
)
