idf_component_register(SRCS "as608.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_uart esp_driver_gpio control_system
                    PRIV_REQUIRES cloud_firebase)
