#ifndef LCD1602_H
#define LCD1602_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Khoi tao LCD1602 qua I2C0 (tu do dia chi 0x27/0x3F neu dia chi truyen vao khong phan hoi) */
esp_err_t lcd1602_init(gpio_num_t sda_pin, gpio_num_t scl_pin, uint8_t i2c_addr);

/* Kiem tra LCD da san sang hoat dong */
bool lcd1602_is_ready(void);

/* Hien thi tron 2 dong 16 ky tu (tu dem khoang trang va chong nhap nhay neu noi dung khong doi) */
void lcd1602_show(const char *line1, const char *line2);

/* Xoa toan bo man hinh LCD */
void lcd1602_clear(void);

/* Dat vi tri con tro (row: 0..1, col: 0..15) */
void lcd1602_set_cursor(uint8_t row, uint8_t col);

/* In chuoi tai vi tri con tro hien tai */
void lcd1602_print(const char *text);

/* In chuoi tai toa do (row, col) */
void lcd1602_print_at(uint8_t row, uint8_t col, const char *text);

/* Bat/tat den nen LCD */
void lcd1602_set_backlight(bool on);

/* Lay 2 dong dang hien thi tren LCD (phuc vu dong bo Web/Firebase) */
void lcd1602_get_last_lines(char line1[17], char line2[17]);

/* Task nhan event tu system_queue va hien thi/log du lieu qua bien extern */
void lcd_task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // LCD1602_H
