idf_component_register(SRCS "smart_key.c"
                    INCLUDE_DIRS "."
                    REQUIRES control_system lcd1602 keypad4x4 rc522 as608 dfplayer)

