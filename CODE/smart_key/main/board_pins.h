#ifndef BOARD_PINS_H
#define BOARD_PINS_H

#include "driver/gpio.h"
#include "driver/uart.h"

/* ============================================================================
 * PINOUT CHÍNH XÁC THEO SCHEMATIC & PCB KICAD (Smart_key.kicad_pcb)
 * Vi điều khiển: U2 = ESP32-S3-WROOM-1
 * ============================================================================ */

/* Khóa chốt điện từ 12V (J8 Lock -> Q1 AO3400A N-MOSFET -> R1 100R -> IO6) */
#define LOCK_CTRL_GPIO          GPIO_NUM_6
#define LOCK_ACTIVE_LEVEL       1   /* HIGH = mở chốt 12V, LOW = đóng khóa */

/* Module âm thanh DFPlayer Mini (U3 DFR0299, UART2 @ 9600 bps)
 * U3.Pin3 (TX) -> net TX_S -> U2.Pin4 (IO4 = ESP32 RX)
 * U3.Pin2 (RX) -> net RX_S -> U2.Pin5 (IO5 = ESP32 TX)
 */
#define DFPLAYER_RX_GPIO        GPIO_NUM_4
#define DFPLAYER_TX_GPIO        GPIO_NUM_5

/* Màn hình LCD 1602 I2C (J2 LCD, I2C0 @ 100 kHz, addr 0x27) */
#define LCD_SDA_GPIO            GPIO_NUM_8
#define LCD_SCL_GPIO            GPIO_NUM_9
#define LCD_I2C_ADDR            0x27

/* Đầu đọc thẻ từ RFID RC522 (J3 RFID, SPI2 @ 1 MHz, 3.3V)
 * J3.8=CS(IO10), J3.6=MOSI(IO11), J3.7=SCK(IO12), J3.5=MISO(IO13), J3.2=RST(IO14)
 */
#define RFID_CS_GPIO            GPIO_NUM_10
#define RFID_MOSI_GPIO          GPIO_NUM_11
#define RFID_SCK_GPIO           GPIO_NUM_12
#define RFID_MISO_GPIO          GPIO_NUM_13
#define RFID_RST_GPIO           GPIO_NUM_14

/* Cảm biến vân tay quang học AS608 (J5 AS608, UART1 @ 57600 bps, 3.3V)
 * Mặc định phần cứng ESP32-S3 là U1TXD=IO17, U1RXD=IO18, nhưng trên PCB J5 đấu:
 *   J5.1 = 3.3V | J5.2 = AS608 TX -> IO17 | J5.3 = AS608 RX -> IO18 | J5.4 = GND
 * Vì vậy đảo lại bằng GPIO Matrix (uart_set_pin): ESP32 TX = GPIO18, ESP32 RX = GPIO17.
 */
#define AS608_UART_NUM          UART_NUM_1
#define AS608_UART_BAUD         57600
#define AS608_TX_GPIO           GPIO_NUM_18     /* ESP32 TX -> AS608 RX (J5.3) */
#define AS608_RX_GPIO           GPIO_NUM_17     /* ESP32 RX <- AS608 TX (J5.2) */

/* Bàn phím ma trận 4x4 (J6 KEYBOARD 8-pin, bỏ trống IO35-37 tránh xung đột Octal PSRAM)
 * Thực tế bàn phím 4x4 cắm vào J6: J6.5..8 = Hàng R1..R4, J6.1..4 = Cột C1..C4
 *   Rows R1..R4: J6.5=IO42, J6.6=IO47, J6.7=IO48, J6.8=IO16
 *   Cols C1..C4: J6.1=IO38, J6.2=IO39, J6.3=IO40, J6.4=IO41
 */
#define KEYPAD_ROW1_GPIO        GPIO_NUM_42
#define KEYPAD_ROW2_GPIO        GPIO_NUM_47
#define KEYPAD_ROW3_GPIO        GPIO_NUM_48
#define KEYPAD_ROW4_GPIO        GPIO_NUM_16

#define KEYPAD_COL1_GPIO        GPIO_NUM_38
#define KEYPAD_COL2_GPIO        GPIO_NUM_39
#define KEYPAD_COL3_GPIO        GPIO_NUM_40
#define KEYPAD_COL4_GPIO        GPIO_NUM_41

/* ============================================================================
 * MÃ TRACK ÂM THANH DFPLAYER MINI (thư mục /mp3/0001.mp3 .. /mp3/0008.mp3)
 * ============================================================================ */
typedef enum {
    TRACK_UNLOCK_OK     = 1, /* Xác thực thành công. Xin mời vào. */
    TRACK_ACCESS_DENIED = 2, /* Xác thực không hợp lệ. Vui lòng thử lại. */
    TRACK_LOCKOUT_ALARM = 3, /* Cảnh báo! Nhập sai quá nhiều lần, tạm khóa 30s. */
    TRACK_DOOR_LOCKED   = 4, /* Cửa đã được khóa an toàn. */
    TRACK_2FA_STEP1_OK  = 5, /* Xác thực lớp một thành công, hoàn tất bước hai. */
    TRACK_2FA_TIMEOUT   = 6, /* Hết thời gian xác thực hai lớp, phiên bị hủy. */
    TRACK_SYSTEM_READY  = 7, /* Hệ thống cửa bảo mật thông minh đã sẵn sàng. */
    TRACK_ENROLL_OK     = 8, /* Đăng ký dữ liệu mới thành công. */
} dfplayer_track_t;

/* Thông số Wi-Fi & Firebase Cloud mặc định (có thể đổi trực tiếp trên Web App) */
#define DEFAULT_AP_SSID         "SmartDoor_Nhom13"
#define DEFAULT_AP_PASS         "12345678"
#define DEFAULT_STA_SSID        ""
#define DEFAULT_STA_PASS        ""

/* Dán URL Firebase Realtime Database của bạn (không có dấu / ở cuối), ví dụ:
 * "https://smartdoor-nhom13-default-rtdb.asia-southeast1.firebasedatabase.app"
 * Có thể để trống ở đây và nhập trực tiếp trên tab Cấu hình của Web App!
 */
#define DEFAULT_FIREBASE_URL    "https://smartdoor-nhom13-default-rtdb.asia-southeast1.firebasedatabase.app"
#define DEFAULT_FIREBASE_AUTH   ""

#endif /* BOARD_PINS_H */
