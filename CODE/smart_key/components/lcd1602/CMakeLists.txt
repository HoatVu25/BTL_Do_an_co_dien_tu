idf_component_register(SRCS "lcd1602.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_i2c esp_rom esp_driver_gpio control_system rc522
                    PRIV_REQUIRES cloud_firebase)
