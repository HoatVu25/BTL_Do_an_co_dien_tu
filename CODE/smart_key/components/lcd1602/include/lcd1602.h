#ifndef LCD1602_H
#define LCD1602_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t lcd1602_init(gpio_num_t sda_pin, gpio_num_t scl_pin, uint8_t i2c_addr);
void lcd1602_clear(void);
void lcd1602_set_cursor(uint8_t row, uint8_t col);
void lcd1602_write_char(uint8_t ch);
void lcd1602_print(const char *text);
void lcd1602_print_at(uint8_t row, uint8_t col, const char *text);
void lcd1602_show(const char *line1, const char *line2);
void lcd1602_set_backlight(bool on);
void lcd1602_set_display(bool on, bool cursor, bool blink);
void lcd1602_create_char(uint8_t slot, const uint8_t pattern[8]);
bool lcd1602_is_ready(void);

#ifdef __cplusplus
}
#endif

#endif // LCD1602_H
