#ifndef KEYPAD4X4_H
#define KEYPAD4X4_H

#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t keypad4x4_init(const gpio_num_t row_pins[4], const gpio_num_t col_pins[4]);
char keypad4x4_get_key(void);
char keypad4x4_get_key_pos(int *row, int *col);

#ifdef __cplusplus
}
#endif

#endif // KEYPAD4X4_H
