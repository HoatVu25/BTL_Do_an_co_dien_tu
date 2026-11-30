idf_component_register(
    SRCS "main.c"
         "test_lock.c"
         "test_lcd.c"
         "test_keypad.c"
         "test_rc522.c"
         "test_as608.c"
         "test_dfplayer.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_timer
)
