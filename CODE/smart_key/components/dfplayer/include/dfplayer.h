#ifndef DFPLAYER_H
#define DFPLAYER_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Khoi tao UART2 (9600 bps), chon the TF/MicroSD va dat am luong mac dinh */
esp_err_t dfplayer_init(gpio_num_t rx_pin, gpio_num_t tx_pin);

/* Kiem tra DFPlayer da khoi tao san sang chua */
bool dfplayer_is_ready(void);

/* Dat am luong (0..30) */
void dfplayer_set_volume(uint8_t volume);

/* Phat file am thanh trong thu muc /mp3/0001.mp3 .. /mp3/9999.mp3 (CMD 0x12) */
void dfplayer_play_mp3(uint16_t track_number);

/* Phat file theo so thu tu vat ly tren the SD (CMD 0x03) */
void dfplayer_play_track(uint16_t track_number);

/* Phat file theo thu muc /01/001.mp3 .. /99/255.mp3 (CMD 0x0F) */
void dfplayer_play_folder(uint8_t folder, uint8_t track);

/* Dung phat am thanh (CMD 0x16) */
void dfplayer_stop(void);

/* Dong bo lai am luong tu cau hinh he thong */
void dfplayer_sync_volume(void);

/* Yeu cau phat thu 1 track tu Web Vercel / Firebase */
void dfplayer_request_play_track(uint16_t track_number);

/* Task nhan event tu system_queue va phat ban ghi tuong ung */
void dfplayer_task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // DFPLAYER_H
