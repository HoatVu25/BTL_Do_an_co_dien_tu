idf_component_register(SRCS "dfplayer.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_uart esp_driver_gpio control_system)
