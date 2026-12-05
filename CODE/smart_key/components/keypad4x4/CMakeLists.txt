idf_component_register(SRCS "keypad4x4.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_gpio esp_rom control_system
                    PRIV_REQUIRES ble_prov)
