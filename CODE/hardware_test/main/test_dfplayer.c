#include "test_common.h"
#include <stdio.h>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DF_UART UART_NUM_2
static bool s_df_inited = false;

static void df_send(uint8_t cmd, uint16_t param)
{
    uint8_t pkt[10] = {
        0x7E, 0xFF, 0x06, cmd, 0x00,
        (uint8_t)(param >> 8), (uint8_t)(param & 0xFF),
        0, 0, 0xEF
    };
    uint16_t sum = 0;
    for (int i = 1; i < 7; i++) sum = (uint16_t)(sum + pkt[i]);
    uint16_t chk = (uint16_t)(0U - sum);
    pkt[7] = (uint8_t)(chk >> 8);
    pkt[8] = (uint8_t)(chk & 0xFF);
    uart_write_bytes(DF_UART, pkt, sizeof(pkt));
    vTaskDelay(pdMS_TO_TICKS(100));
}

static void ensure_df_uart(void)
{
    if (s_df_inited) return;
    const uart_config_t cfg = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    uart_driver_install(DF_UART, 256, 0, 0, NULL, 0);
    uart_param_config(DF_UART, &cfg);
    uart_set_pin(DF_UART, TEST_DFPLAYER_TX_GPIO, TEST_DFPLAYER_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    s_df_inited = true;
    vTaskDelay(pdMS_TO_TICKS(1000));
    df_send(0x09, 0x0002); /* Chon TF/SD Card */
}

void run_test_dfplayer(void)
{
    ensure_df_uart();
    int vol = 25;
    df_send(0x06, (uint16_t)vol);

    printf("\n================ [6] TEST DFPLAYER MINI + LOA 8 OHM ================\n");
    printf("Pin PCB (U3): RX=GPIO%d (U3.TX), TX=GPIO%d (U3.RX), 9600 bps, 5V\n",
           TEST_DFPLAYER_RX_GPIO, TEST_DFPLAYER_TX_GPIO);

    /* Truy van so file tren the SD (CMD 0x48) de kiem tra phan hoi 2 chieu */
    uart_flush_input(DF_UART);
    df_send(0x48, 0x0000);
    uint8_t rx[16];
    int n = uart_read_bytes(DF_UART, rx, sizeof(rx), pdMS_TO_TICKS(500));
    if (n >= 10 && rx[0] == 0x7E && rx[3] == 0x48) {
        uint16_t files = (uint16_t)(((uint16_t)rx[5] << 8) | rx[6]);
        printf("[DFPlayer] OK! Da nhan phan hoi UART2 -> Tim thay %u file tren the MicroSD.\n", files);
    } else {
        printf("[DFPlayer] Khong nhan phan hoi truy van (van co the phat duoc neu TX OK, hoac kiem tra the SD FAT32).\n");
    }

    printf("Lenh:\n");
    printf("  [1]..[8] Phat thu /mp3/0001.mp3 .. /mp3/0008.mp3\n");
    printf("  [+] / [-] Tang / Giam am luong (hien tai: %d/30)\n", vol);
    printf("  [s] Dung phat | [q] Quay lai Menu\n");
    printf("====================================================================\n");

    while (true) {
        int ch = console_read_char_nonblock();
        if (ch == 'q' || ch == 'Q') {
            df_send(0x16, 0);
            printf("[DFPlayer] Thoat test am thanh.\n");
            return;
        }
        if (ch >= '1' && ch <= '8') {
            uint16_t trk = (uint16_t)(ch - '0');
            printf("[DFPlayer] Dang phat /mp3/%04u.mp3 (am luong %d/30)...\n", trk, vol);
            df_send(0x12, trk);
        } else if (ch == '+') {
            if (vol < 30) vol += 2;
            df_send(0x06, (uint16_t)vol);
            printf("[DFPlayer] Am luong = %d/30\n", vol);
        } else if (ch == '-') {
            if (vol > 0) vol -= 2;
            df_send(0x06, (uint16_t)vol);
            printf("[DFPlayer] Am luong = %d/30\n", vol);
        } else if (ch == 's' || ch == 'S') {
            df_send(0x16, 0);
            printf("[DFPlayer] Da dung phat.\n");
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
