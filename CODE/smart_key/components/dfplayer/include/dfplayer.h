#ifndef DFPLAYER_H
#define DFPLAYER_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t dfplayer_init(gpio_num_t rx_pin, gpio_num_t tx_pin);
bool dfplayer_is_ready(void);

/* Đặt âm lượng 0..30 */
void dfplayer_set_volume(uint8_t volume);

/* Phát file /mp3/0001.mp3 .. /mp3/9999.mp3 (CMD 0x12 chuẩn DFPlayer Mini) */
void dfplayer_play_mp3(uint16_t track_number);

/* Alias tương thích ngược */
void dfplayer_play_track(uint16_t track_number);

void dfplayer_stop(void);

#ifdef __cplusplus
}
#endif

#endif // DFPLAYER_H
