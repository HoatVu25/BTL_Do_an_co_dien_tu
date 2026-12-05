#ifndef RC522_H
#define RC522_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Khoi tao RC522 qua SPI2 (reset cung, kiem tra phien ban chip, bat anten) */
esp_err_t rc522_init(gpio_num_t cs_pin, gpio_num_t mosi_pin, gpio_num_t sck_pin,
                     gpio_num_t miso_pin, gpio_num_t rst_pin);

/* Kiem tra RC522 da khoi tao san sang chua */
bool rc522_is_ready(void);

/* Kiem tra lai ket noi RC522 tren SPI2 */
bool rc522_check_connection(void);

/* Quet va doc UID 4 byte cua the RFID */
bool rc522_read_uid(uint8_t uid[4]);

/* Kiem tra UID co nam trong danh sach the hop le khong */
bool rc522_uid_match(const uint8_t uid[4], const uint8_t allowed[][4], size_t count);

/* Chuyen UID 4 byte thanh chuoi HEX "AA:BB:CC:DD" (can buffer >= 12 byte) */
void rc522_uid_to_str(const uint8_t uid[4], char out[12]);

/* Dat thong tin quet & them the RFID truc tiep tu xa (Web Vercel / Firebase) */
void rc522_set_remote_scan_add(double req_id, const char *name);

/* Task quet kiem tra va them/xoa the RFID RC522 */
void rfid_task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // RC522_H
