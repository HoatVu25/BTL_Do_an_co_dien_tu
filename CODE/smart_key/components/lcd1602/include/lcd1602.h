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
void lcd1602_show(const char *line1, const char *line2);
bool lcd1602_is_ready(void);

#ifdef __cplusplus
}
#endif

#endif // LCD1602_H
