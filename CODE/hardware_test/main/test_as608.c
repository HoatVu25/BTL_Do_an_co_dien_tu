#include "test_common.h"
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define AS608_UART TEST_AS608_UART_NUM
static bool s_uart_inited = false;

static esp_err_t ensure_as608_uart(void)
{
    if (s_uart_inited) return ESP_OK;
    const uart_config_t cfg = {
        .baud_rate = TEST_AS608_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    /* Reset chân IO17/IO18 để hủy ánh xạ UART1 mặc định trước khi tự định nghĩa lại */
    gpio_reset_pin(TEST_AS608_TX_GPIO);
    gpio_reset_pin(TEST_AS608_RX_GPIO);

    esp_err_t err = uart_param_config(AS608_UART, &cfg);
    if (err != ESP_OK) return err;

    /* Tự định nghĩa chân UART1: ESP32 TX = GPIO18 (vào AS608 RX), ESP32 RX = GPIO17 (từ AS608 TX) */
    err = uart_set_pin(AS608_UART, TEST_AS608_TX_GPIO, TEST_AS608_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    err = uart_driver_install(AS608_UART, 256, 0, 0, NULL, 0);
    if (err != ESP_OK) return err;

    s_uart_inited = true;
    vTaskDelay(pdMS_TO_TICKS(350));
    return ESP_OK;
}

static uint16_t checksum16(const uint8_t *d, size_t n)
{
    uint16_t s = 0;
    for (size_t i = 0; i < n; i++) s = (uint16_t)(s + d[i]);
    return s;
}

static bool as608_txrx(const uint8_t *params, size_t plen, uint8_t *ack, size_t acap, size_t *alen, uint32_t to_ms)
{
    uint8_t pkt[32];
    *alen = 0;
    if (plen + 11 > sizeof(pkt)) return false;

    uint16_t pkg_len = (uint16_t)(plen + 2);
    pkt[0] = 0xEF; pkt[1] = 0x01;
    memset(&pkt[2], 0xFF, 4);
    pkt[6] = 0x01;
    pkt[7] = (uint8_t)(pkg_len >> 8);
    pkt[8] = (uint8_t)pkg_len;
    memcpy(&pkt[9], params, plen);
    uint16_t sum = checksum16(&pkt[6], plen + 3);
    pkt[9 + plen]  = (uint8_t)(sum >> 8);
    pkt[10 + plen] = (uint8_t)sum;

    uart_flush_input(AS608_UART);
    uart_write_bytes(AS608_UART, pkt, plen + 11);

    uint8_t rx[64];
    size_t rcv = 0;
    TickType_t t0 = xTaskGetTickCount();
    while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(to_ms) && rcv < sizeof(rx)) {
        int n = uart_read_bytes(AS608_UART, &rx[rcv], sizeof(rx) - rcv, pdMS_TO_TICKS(30));
        if (n > 0) rcv += (size_t)n;
        for (size_t i = 0; i + 9 <= rcv; i++) {
            if (rx[i] != 0xEF || rx[i + 1] != 0x01 || rx[i + 6] != 0x07) continue;
            size_t rlen = ((size_t)rx[i + 7] << 8) | rx[i + 8];
            if (rlen < 3 || rlen > acap + 2 || i + 9 + rlen > rcv) continue;
            size_t pay = rlen - 2;
            uint16_t exp = checksum16(&rx[i + 6], rlen + 1);
            uint16_t got = (uint16_t)(((uint16_t)rx[i + 7 + rlen] << 8) | rx[i + 8 + rlen]);
            if (exp != got || pay == 0) return false;
            memcpy(ack, &rx[i + 9], pay);
            *alen = pay;
            return true;
        }
    }
    return false;
}

bool quick_check_as608(uint16_t *capacity, uint16_t *count)
{
    if (capacity) *capacity = 0;
    if (count) *count = 0;
    if (ensure_as608_uart() != ESP_OK) return false;

    const uint8_t vfy[] = { 0x13, 0, 0, 0, 0 };
    uint8_t ack[24];
    size_t alen = 0;
    bool ok = false;
    for (int attempt = 0; attempt < 3; attempt++) {
        if (as608_txrx(vfy, sizeof(vfy), ack, sizeof(ack), &alen, 400) && ack[0] == 0x00) {
            ok = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    if (!ok) {
        return false;
    }

    const uint8_t sysp[] = { 0x0F };
    if (as608_txrx(sysp, 1, ack, sizeof(ack), &alen, 400) && ack[0] == 0x00 && alen >= 17) {
        if (capacity) *capacity = (uint16_t)(((uint16_t)ack[5] << 8) | ack[6]);
    }
    const uint8_t tnum[] = { 0x1D };
    if (as608_txrx(tnum, 1, ack, sizeof(ack), &alen, 400) && ack[0] == 0x00 && alen >= 3) {
        if (count) *count = (uint16_t)(((uint16_t)ack[1] << 8) | ack[2]);
    }
    return true;
}

static void enroll_test_id1(void)
{
    const uint8_t cap[] = {0x01}, c1[] = {0x02, 1}, c2[] = {0x02, 2}, reg[] = {0x05}, st[] = {0x06, 1, 0, 1};
    uint8_t ack[8] = {0xFF}; size_t alen = 0;

    printf("[AS608] Buoc 1/2: Dat ngon tay len cam bien (cho 10s)...\n");
    TickType_t t0 = xTaskGetTickCount();
    while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(10000)) {
        if (as608_txrx(cap, 1, ack, sizeof(ack), &alen, 400) && ack[0] == 0x00) break;
        vTaskDelay(pdMS_TO_TICKS(80));
    }
    if (ack[0] != 0x00 || !as608_txrx(c1, 2, ack, sizeof(ack), &alen, 500) || ack[0] != 0x00) {
        printf("[AS608] That bai o buoc 1!\n");
        return;
    }

    printf("[AS608] Nhac ngon tay ra...\n");
    t0 = xTaskGetTickCount();
    while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(5000)) {
        if (as608_txrx(cap, 1, ack, sizeof(ack), &alen, 400) && ack[0] == 0x02) break;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(400));

    printf("[AS608] Buoc 2/2: Dat lai cung ngon tay (cho 10s)...\n");
    ack[0] = 0xFF;
    t0 = xTaskGetTickCount();
    while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(10000)) {
        if (as608_txrx(cap, 1, ack, sizeof(ack), &alen, 400) && ack[0] == 0x00) break;
        vTaskDelay(pdMS_TO_TICKS(80));
    }
    if (ack[0] != 0x00 || !as608_txrx(c2, 2, ack, sizeof(ack), &alen, 500) || ack[0] != 0x00) {
        printf("[AS608] That bai o buoc 2!\n");
        return;
    }

    if (as608_txrx(reg, 1, ack, sizeof(ack), &alen, 500) && ack[0] == 0x00 &&
        as608_txrx(st, 4, ack, sizeof(ack), &alen, 500) && ack[0] == 0x00) {
        printf("[AS608] THANH CONG! Da luu mau van tay vao ID #1.\n");
    } else {
        printf("[AS608] Hai lan dat ngon tay khong khop hoac loi luu!\n");
    }
}

void run_test_as608(void)
{
    printf("\n================ [5] TEST CAM BIEN VAN TAY AS608 ================\n");
    printf("Pin PCB (J5): RX=GPIO%d (AS608 TX), TX=GPIO%d (AS608 RX), 57600 bps, 3.3V\n",
           TEST_AS608_RX_GPIO, TEST_AS608_TX_GPIO);

    uint16_t cap_sz = 0, tpl_cnt = 0;
    if (!quick_check_as608(&cap_sz, &tpl_cnt)) {
        printf("[AS608] LOI: Khong nhan phan hoi tu AS608!\n");
        printf("        Kiem tra: Nguon 3.3V (J5.1), GND (J5.4), hoac thu dao chieu day TX/RX (IO17/IO18).\n");
        return;
    }

    printf("[AS608] OK! Dung luong thuc te = %u mau | Dang luu = %u mau\n", cap_sz, tpl_cnt);
    printf("Lenh:\n");
    printf("  [e] Dang ky thu mau van tay vao ID #1\n");
    printf("  [d] Xoa mau ID #1\n");
    printf("  (Hoac cham ngon tay truc tiep len cam bien de test nhan dien)\n");
    printf("  [q] Quay lai Menu\n");
    printf("=================================================================\n");

    const uint16_t srch_cnt = cap_sz > 0 ? cap_sz : 0x00A3U;
    const uint8_t cap[]  = { 0x01 };
    const uint8_t conv[] = { 0x02, 0x01 };
    const uint8_t srch[] = { 0x04, 0x01, 0x00, 0x00, (uint8_t)(srch_cnt >> 8), (uint8_t)srch_cnt };
    bool prev_finger = false;

    while (true) {
        int ch = console_read_char_nonblock();
        if (ch == 'q' || ch == 'Q') {
            printf("[AS608] Thoat test AS608.\n");
            return;
        }
        if (ch == 'e' || ch == 'E') {
            enroll_test_id1();
        } else if (ch == 'd' || ch == 'D') {
            const uint8_t del[] = { 0x0C, 0x00, 0x01, 0x00, 0x01 };
            uint8_t ack[8]; size_t alen = 0;
            bool ok = as608_txrx(del, sizeof(del), ack, sizeof(ack), &alen, 500) && ack[0] == 0x00;
            printf("[AS608] Xoa ID #1: %s\n", ok ? "OK" : "THAT BAI");
        }

        uint8_t ack[8]; size_t alen = 0;
        if (as608_txrx(cap, 1, ack, sizeof(ack), &alen, 400)) {
            if (ack[0] == 0x00) {
                if (!prev_finger) {
                    prev_finger = true;
                    if (as608_txrx(conv, 2, ack, sizeof(ack), &alen, 400) && ack[0] == 0x00 &&
                        as608_txrx(srch, sizeof(srch), ack, sizeof(ack), &alen, 500) && ack[0] == 0x00 && alen >= 5) {
                        uint16_t fid   = (uint16_t)(((uint16_t)ack[1] << 8) | ack[2]);
                        uint16_t score = (uint16_t)(((uint16_t)ack[3] << 8) | ack[4]);
                        printf("[AS608] KHOP VAN TAY! ID = #%u | Diem tin cay = %u\n", fid, score);
                    } else {
                        printf("[AS608] Phat hien ngon tay nhung KHONG KHOP mau nao!\n");
                    }
                }
            } else if (ack[0] == 0x02) {
                prev_finger = false;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
