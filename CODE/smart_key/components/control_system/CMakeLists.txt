idf_component_register(SRCS "control_system.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_gpio freertos
                    PRIV_REQUIRES nvs_flash lcd1602 keypad4x4 rc522 as608 dfplayer cloud_firebase)
