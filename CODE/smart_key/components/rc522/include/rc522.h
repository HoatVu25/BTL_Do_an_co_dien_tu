#ifndef RC522_H
#define RC522_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t rc522_init(gpio_num_t cs_pin, gpio_num_t mosi_pin, gpio_num_t sck_pin, gpio_num_t miso_pin, gpio_num_t rst_pin);
bool rc522_is_ready(void);
bool rc522_read_uid(uint8_t uid[4]);

#ifdef __cplusplus
}
#endif

#endif // RC522_H
