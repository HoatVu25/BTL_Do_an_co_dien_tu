idf_component_register(SRCS "rc522.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_gpio esp_driver_spi esp_rom control_system
                    PRIV_REQUIRES cloud_firebase)
