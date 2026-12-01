#ifndef TEST_COMMON_H
#define TEST_COMMON_H

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/uart.h"

/* ============================================================================
 * PINOUT CHUẨN THEO PCB KICAD (Smart_key.kicad_pcb — ESP32-S3-WROOM-1)
 * ============================================================================ */
#define TEST_LOCK_GPIO          GPIO_NUM_6      /* J8 / Q1 AO3400A (Active HIGH) */

#define TEST_DFPLAYER_RX_GPIO   GPIO_NUM_4      /* U3.TX -> ESP32 RX (UART2) */
#define TEST_DFPLAYER_TX_GPIO   GPIO_NUM_5      /* U3.RX -> ESP32 TX (UART2) */

#define TEST_LCD_SDA_GPIO       GPIO_NUM_8      /* J2.3 SDA (I2C0) */
#define TEST_LCD_SCL_GPIO       GPIO_NUM_9      /* J2.4 SCL (I2C0) */

#define TEST_RFID_CS_GPIO       GPIO_NUM_10     /* J3.8 CS/SDA (SPI2) */
#define TEST_RFID_MOSI_GPIO     GPIO_NUM_11     /* J3.6 MOSI */
#define TEST_RFID_SCK_GPIO      GPIO_NUM_12     /* J3.7 SCK */
#define TEST_RFID_MISO_GPIO     GPIO_NUM_13     /* J3.5 MISO */
#define TEST_RFID_RST_GPIO      GPIO_NUM_14     /* J3.2 RST */

/* AS608 UART1: Đảo chân qua GPIO Matrix (mặc định ESP32-S3 là IO17=TX, IO18=RX)
 * Vì trên mạch J5.2 (AS608 TX) nối IO17 và J5.3 (AS608 RX) nối IO18
 * => Đặt ESP32 TX = GPIO18, ESP32 RX = GPIO17.
 */
#define TEST_AS608_UART_NUM     UART_NUM_1
#define TEST_AS608_BAUD         57600
#define TEST_AS608_TX_GPIO      GPIO_NUM_18     /* ESP32 TX -> AS608 RX (J5.3) */
#define TEST_AS608_RX_GPIO      GPIO_NUM_17     /* ESP32 RX <- AS608 TX (J5.2) */

/* J6 KEYBOARD 8-pin (J6.5..8 = Hàng R1..R4, J6.1..4 = Cột C1..C4; bỏ trống IO35-37) */
#define TEST_KP_R1_GPIO         GPIO_NUM_42     /* J6.5 */
#define TEST_KP_R2_GPIO         GPIO_NUM_47     /* J6.6 */
#define TEST_KP_R3_GPIO         GPIO_NUM_48     /* J6.7 */
#define TEST_KP_R4_GPIO         GPIO_NUM_16     /* J6.8 */
#define TEST_KP_C1_GPIO         GPIO_NUM_38     /* J6.1 */
#define TEST_KP_C2_GPIO         GPIO_NUM_39     /* J6.2 */
#define TEST_KP_C3_GPIO         GPIO_NUM_40     /* J6.3 */
#define TEST_KP_C4_GPIO         GPIO_NUM_41     /* J6.4 */

/* ============================================================================
 * CHẾ ĐỘ CHẠY MẶC ĐỊNH KHI BẬT NGUỒN
 *   0 = Menu tương tác qua Serial Monitor (gõ 0..6 để chọn test)
 *   1 = Chạy thẳng test Khóa chốt LY-03 12VDC
 *   2 = Chạy thẳng test LCD 1602 I2C (kèm quét địa chỉ I2C)
 *   3 = Chạy thẳng test Bàn phím ma trận 4x4 (in rõ chân GPIO)
 *   4 = Chạy thẳng test RFID RC522
 *   5 = Chạy thẳng test Cảm biến vân tay AS608
 *   6 = Chạy thẳng test DFPlayer Mini + Loa 8 Ohm
 * ============================================================================ */
#define AUTO_TEST_MODE          0

/* Đọc 1 ký tự từ console UART0 (không chặn; trả về -1 nếu chưa có phím) */
int console_read_char_nonblock(void);

/* Các hàm test từng linh kiện */
void run_test_lock(void);
void run_test_lcd(void);
void run_test_keypad(void);
void run_test_rc522(void);
void run_test_as608(void);
void run_test_dfplayer(void);

/* Quét chẩn đoán nhanh toàn bộ module */
bool quick_check_lcd(uint8_t *found_addr);
bool quick_check_rc522(uint8_t *version);
bool quick_check_as608(uint16_t *capacity, uint16_t *count);

#endif /* TEST_COMMON_H */
