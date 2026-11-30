#include "test_common.h"
#include <stdio.h>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

int console_read_char_nonblock(void)
{
    uint8_t ch = 0;
    int len = uart_read_bytes(UART_NUM_0, &ch, 1, 0);
    if (len == 1) {
        if (ch == '\r' || ch == '\n') return -1;
        return (int)ch;
    }
    return -1;
}

static void run_quick_auto_check(void)
{
    printf("\n================ [0] QUET CHAN DOAN NHANH TOAN BO PCB ================\n");

    uint8_t lcd_addr = 0;
    bool lcd_ok = quick_check_lcd(&lcd_addr);
    printf("  1. LCD 1602 I2C (SDA=IO%d, SCL=IO%d) : %s",
           TEST_LCD_SDA_GPIO, TEST_LCD_SCL_GPIO, lcd_ok ? "PASS" : "FAIL");
    if (lcd_ok) printf(" (dia chi 0x%02X)", lcd_addr);
    printf("\n");

    uint8_t rc_ver = 0;
    bool rc_ok = quick_check_rc522(&rc_ver);
    printf("  2. RFID RC522   (SPI2 IO10..14)      : %s (Version=0x%02X)\n",
           rc_ok ? "PASS" : "FAIL", rc_ver);

    uint16_t fp_cap = 0, fp_cnt = 0;
    bool fp_ok = quick_check_as608(&fp_cap, &fp_cnt);
    printf("  3. AS608 UART1  (RX=IO%d, TX=IO%d)   : %s",
           TEST_AS608_RX_GPIO, TEST_AS608_TX_GPIO, fp_ok ? "PASS" : "FAIL");
    if (fp_ok) printf(" (dung luong=%u, da luu=%u)", fp_cap, fp_cnt);
    printf("\n");

    printf("  4. Khoa LY-03   (GPIO%d)              : Chon [1] de test kich chot thuc te\n", TEST_LOCK_GPIO);
    printf("  5. Keypad 4x4   (J6 8-pin)           : Chon [3] de bam test tung phim\n");
    printf("  6. DFPlayer     (RX=IO%d, TX=IO%d)    : Chon [6] de phat thu am thanh\n",
           TEST_DFPLAYER_RX_GPIO, TEST_DFPLAYER_TX_GPIO);
    printf("======================================================================\n");
}

static void print_main_menu(void)
{
    printf("\n======================================================================\n");
    printf("   SMARTDOOR S3 — BO TEST PHAN CUNG DOC LAP (PCB Smart_key KiCad)\n");
    printf("======================================================================\n");
    printf("  [0] Quet chan doan nhanh (LCD + RC522 + AS608)\n");
    printf("  [1] Test Khoa chot dien tu LY-03 12VDC (GPIO6 / MOSFET AO3400A)\n");
    printf("  [2] Test Man hinh LCD 1602 I2C + Quet dia chi I2C (IO8/IO9)\n");
    printf("  [3] Test Ban phim ma tran 4x4 + In dung cap chan GPIO (J6)\n");
    printf("  [4] Test Dau doc the tu RFID RC522 (SPI2 IO10..14)\n");
    printf("  [5] Test Cam bien van tay AS608 (UART1 IO17/IO18 - quet/dang ky)\n");
    printf("  [6] Test Module am thanh DFPlayer Mini + Loa 8 Ohm (UART2 IO4/IO5)\n");
    printf("======================================================================\n");
    printf("Nhap so [0-6] tren Serial Monitor de bat dau test: \n");
}

void app_main(void)
{
    /* Bat driver doc RX tren UART0 (J1) de nhan phim tu idf.py monitor */
    uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);

    /* Dam bao khoa chot LY-03 luon KHOA (LOW) khi khoi dong */
    gpio_reset_pin(TEST_LOCK_GPIO);
    gpio_set_direction(TEST_LOCK_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(TEST_LOCK_GPIO, 0);

    vTaskDelay(pdMS_TO_TICKS(500));

#if AUTO_TEST_MODE == 1
    run_test_lock();
#elif AUTO_TEST_MODE == 2
    run_test_lcd();
#elif AUTO_TEST_MODE == 3
    run_test_keypad();
#elif AUTO_TEST_MODE == 4
    run_test_rc522();
#elif AUTO_TEST_MODE == 5
    run_test_as608();
#elif AUTO_TEST_MODE == 6
    run_test_dfplayer();
#endif

    print_main_menu();

    while (true) {
        int ch = console_read_char_nonblock();
        if (ch != -1) {
            switch (ch) {
                case '0': run_quick_auto_check(); print_main_menu(); break;
                case '1': run_test_lock();        print_main_menu(); break;
                case '2': run_test_lcd();         print_main_menu(); break;
                case '3': run_test_keypad();      print_main_menu(); break;
                case '4': run_test_rc522();       print_main_menu(); break;
                case '5': run_test_as608();       print_main_menu(); break;
                case '6': run_test_dfplayer();    print_main_menu(); break;
                default:
                    print_main_menu();
                    break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
