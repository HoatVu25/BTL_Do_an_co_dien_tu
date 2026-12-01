#include "as608.h"
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "AS608";
#define AS608_UART UART_NUM_1
#define BUF_SIZE   256

static bool s_ready = false;
static SemaphoreHandle_t s_as608_mutex = NULL;

static uint16_t calc_checksum(const uint8_t *data, size_t len)
{
    uint16_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = (uint16_t)(sum + data[i]);
    }
    return sum;
}

static bool as608_cmd(const uint8_t *params, size_t param_len,
                      uint8_t *ack, size_t ack_cap, size_t *ack_len,
                      uint32_t timeout_ms)
{
    uint8_t packet[32];
    *ack_len = 0;
    if (param_len + 11 > sizeof(packet)) return false;

    const uint16_t pkg_len = (uint16_t)(param_len + 2);
    packet[0] = 0xEFU;
    packet[1] = 0x01U;
    memset(&packet[2], 0xFF, 4);
    packet[6] = 0x01U;
    packet[7] = (uint8_t)(pkg_len >> 8U);
    packet[8] = (uint8_t)pkg_len;
    memcpy(&packet[9], params, param_len);

    uint16_t sum = calc_checksum(&packet[6], param_len + 3);
    packet[9 + param_len] = (uint8_t)(sum >> 8U);
    packet[10 + param_len] = (uint8_t)sum;

    uart_flush_input(AS608_UART);
    if (uart_write_bytes(AS608_UART, packet, param_len + 11) != (int)(param_len + 11)) {
        return false;
    }

    uint8_t rx[64];
    size_t rcv = 0;
    const TickType_t start = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(timeout_ms);

    while ((xTaskGetTickCount() - start) < limit && rcv < sizeof(rx)) {
        int cnt = uart_read_bytes(AS608_UART, &rx[rcv], sizeof(rx) - rcv, pdMS_TO_TICKS(25));
        if (cnt > 0) rcv += (size_t)cnt;

        for (size_t i = 0; i + 9 <= rcv; i++) {
            if (rx[i] != 0xEFU || rx[i + 1] != 0x01U || rx[i + 6] != 0x07U) continue;
            size_t resp_len = ((size_t)rx[i + 7] << 8U) | rx[i + 8];
            if (resp_len < 3 || resp_len > ack_cap + 2 || i + 9 + resp_len > rcv) continue;

            size_t payload_len = resp_len - 2;
            uint16_t exp_sum = calc_checksum(&rx[i + 6], resp_len + 1);
            uint16_t act_sum = (uint16_t)(((uint16_t)rx[i + 7 + resp_len] << 8U) | rx[i + 8 + resp_len]);
            if (exp_sum != act_sum || payload_len == 0) return false;

            memcpy(ack, &rx[i + 9], payload_len);
            *ack_len = payload_len;
            return true;
        }
    }
    return false;
}

esp_err_t as608_init(gpio_num_t rx_pin, gpio_num_t tx_pin)
{
    if (!s_as608_mutex) {
        s_as608_mutex = xSemaphoreCreateRecursiveMutex();
    }

    const uart_config_t uart_config = {
        .baud_rate = 57600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    /* Reset chân IO trước để hủy ánh xạ UART1 mặc định (IO17=U1TXD, IO18=U1RXD) */
    gpio_reset_pin(tx_pin);
    gpio_reset_pin(rx_pin);

    esp_err_t err = uart_param_config(AS608_UART, &uart_config);
    if (err != ESP_OK) return err;

    /* Tự định nghĩa chân UART1 qua GPIO Matrix: ESP32 TX = tx_pin (18), ESP32 RX = rx_pin (17) */
    err = uart_set_pin(AS608_UART, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    err = uart_driver_install(AS608_UART, BUF_SIZE, 0, 0, NULL, 0);
    if (err != ESP_OK) return err;

    /* Chờ AS608 ổn định sau khi cấp nguồn (500ms) và thử bắt tay VfyPwd tối đa 3 lần */
    vTaskDelay(pdMS_TO_TICKS(500));
    const uint8_t vfy_pwd[] = {0x13U, 0x00U, 0x00U, 0x00U, 0x00U};
    uint8_t resp[8];
    size_t resp_len = 0;

    if (s_as608_mutex) xSemaphoreTakeRecursive(s_as608_mutex, portMAX_DELAY);
    s_ready = false;
    for (int attempt = 0; attempt < 3; attempt++) {
        if (as608_cmd(vfy_pwd, sizeof(vfy_pwd), resp, sizeof(resp), &resp_len, 400) &&
            resp_len >= 1 && resp[0] == 0x00U) {
            s_ready = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    if (s_as608_mutex) xSemaphoreGiveRecursive(s_as608_mutex);

    if (s_ready) {
        ESP_LOGI(TAG, "AS608 detected on UART1 (ESP32 TX=GPIO%d -> AS608 RX, ESP32 RX=GPIO%d <- AS608 TX)",
                 tx_pin, rx_pin);
        return ESP_OK;
    }

    ESP_LOGW(TAG, "AS608 UART1 remapped (ESP32 TX=GPIO%d, RX=GPIO%d) but handshake failed",
             tx_pin, rx_pin);
    return ESP_ERR_NOT_FOUND;
}

bool as608_is_ready(void)
{
    return s_ready;
}

bool as608_poll_identify(uint16_t *finger_id, bool *finger_present)
{
    if (finger_present) *finger_present = false;
    if (finger_id) *finger_id = 0;

    const uint8_t cap[]  = {0x01U};
    const uint8_t conv[] = {0x02U, 0x01U};
    const uint8_t srch[] = {0x04U, 0x01U, 0x00U, 0x00U, 0x00U, 0xA3U}; /* Search ID 0..162 */
    uint8_t resp[8];
    size_t resp_len = 0;
    bool matched = false;

    if (s_as608_mutex) xSemaphoreTakeRecursive(s_as608_mutex, portMAX_DELAY);
    if (!as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400)) {
        goto done;
    }
    if (resp[0] == 0x02U) {
        /* Không có ngón tay trên cảm biến */
        s_ready = true;
        goto done;
    }
    if (resp[0] != 0x00U) {
        goto done;
    }

    s_ready = true;
    if (finger_present) *finger_present = true;

    if (!as608_cmd(conv, sizeof(conv), resp, sizeof(resp), &resp_len, 500) || resp[0] != 0x00U) {
        goto done;
    }
    if (!as608_cmd(srch, sizeof(srch), resp, sizeof(resp), &resp_len, 600) ||
        resp[0] != 0x00U || resp_len < 5) {
        goto done;
    }

    const uint16_t fid = (uint16_t)(((uint16_t)resp[1] << 8U) | resp[2]);
    const uint16_t score = (uint16_t)(((uint16_t)resp[3] << 8U) | resp[4]);
    if (finger_id) *finger_id = fid;
    ESP_LOGI(TAG, "Fingerprint matched: ID=%u, score=%u", (unsigned)fid, (unsigned)score);
    matched = true;

done:
    if (s_as608_mutex) xSemaphoreGiveRecursive(s_as608_mutex);
    return matched;
}

static void notify_cb(as608_progress_cb_t cb, void *ctx, const char *msg, bool done, bool ok)
{
    if (cb) cb(msg, done, ok, ctx);
}

bool as608_enroll(uint16_t id, as608_progress_cb_t cb, void *ctx)
{
    const uint8_t cap[]   = {0x01U};
    const uint8_t conv1[] = {0x02U, 0x01U};
    const uint8_t conv2[] = {0x02U, 0x02U};
    const uint8_t reg[]   = {0x05U};
    const uint8_t store[] = {0x06U, 0x01U, (uint8_t)(id >> 8U), (uint8_t)id};
    uint8_t resp[8];
    size_t resp_len = 0;
    bool ok = false;

    if (s_as608_mutex) xSemaphoreTakeRecursive(s_as608_mutex, portMAX_DELAY);

    /* Bước 1: Quét ngón tay lần 1 */
    notify_cb(cb, ctx, "Buoc 1/2: Dat ngon tay len cam bien AS608...", false, false);
    TickType_t start = xTaskGetTickCount();
    bool captured = false;
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(12000)) {
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp[0] == 0x00U) {
            captured = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(80));
    }
    if (!captured) {
        notify_cb(cb, ctx, "Het thoi gian cho dat ngon tay lan 1!", true, false);
        goto done;
    }
    if (!as608_cmd(conv1, sizeof(conv1), resp, sizeof(resp), &resp_len, 500) || resp[0] != 0x00U) {
        notify_cb(cb, ctx, "Anh van tay lan 1 bi mo, vui long thu lai!", true, false);
        goto done;
    }

    /* Chờ nhấc ngón tay ra */
    notify_cb(cb, ctx, "Nhac ngon tay ra khoi cam bien...", false, false);
    start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(5000)) {
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp[0] == 0x02U) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(400));

    /* Bước 2: Quét ngón tay lần 2 */
    notify_cb(cb, ctx, "Buoc 2/2: Dat lai cung ngon tay lan 2...", false, false);
    start = xTaskGetTickCount();
    captured = false;
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(12000)) {
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp[0] == 0x00U) {
            captured = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(80));
    }
    if (!captured) {
        notify_cb(cb, ctx, "Het thoi gian cho dat ngon tay lan 2!", true, false);
        goto done;
    }
    if (!as608_cmd(conv2, sizeof(conv2), resp, sizeof(resp), &resp_len, 500) || resp[0] != 0x00U) {
        notify_cb(cb, ctx, "Anh van tay lan 2 bi mo, vui long thu lai!", true, false);
        goto done;
    }

    /* Ghép mẫu & lưu vào Flash AS608 */
    if (!as608_cmd(reg, sizeof(reg), resp, sizeof(resp), &resp_len, 600) || resp[0] != 0x00U) {
        notify_cb(cb, ctx, "Hai lan dat ngon tay khong khop nhau!", true, false);
        goto done;
    }
    if (!as608_cmd(store, sizeof(store), resp, sizeof(resp), &resp_len, 600) || resp[0] != 0x00U) {
        notify_cb(cb, ctx, "Loi luu mau van tay vao bo nho AS608!", true, false);
        goto done;
    }

    char ok_msg[64];
    snprintf(ok_msg, sizeof(ok_msg), "Dang ky van tay ID #%u thanh cong!", (unsigned)id);
    notify_cb(cb, ctx, ok_msg, true, true);
    s_ready = true;
    ok = true;

    /* Chờ nhấc tay (tối đa 3s) để tránh vòng quét chính mở khóa ngay sau khi đăng ký */
    start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(3000)) {
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp[0] == 0x02U) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }

done:
    if (s_as608_mutex) xSemaphoreGiveRecursive(s_as608_mutex);
    return ok;
}

bool as608_delete_model(uint16_t id)
{
    const uint8_t del[] = {0x0CU, (uint8_t)(id >> 8U), (uint8_t)id, 0x00U, 0x01U};
    uint8_t resp[8];
    size_t resp_len = 0;
    if (s_as608_mutex) xSemaphoreTakeRecursive(s_as608_mutex, portMAX_DELAY);
    const bool ok = as608_cmd(del, sizeof(del), resp, sizeof(resp), &resp_len, 500) && resp[0] == 0x00U;
    if (s_as608_mutex) xSemaphoreGiveRecursive(s_as608_mutex);
    return ok;
}

bool as608_empty_database(void)
{
    const uint8_t cmd[] = {0x0DU};
    uint8_t resp[8];
    size_t resp_len = 0;
    if (s_as608_mutex) xSemaphoreTakeRecursive(s_as608_mutex, portMAX_DELAY);
    const bool ok = as608_cmd(cmd, sizeof(cmd), resp, sizeof(resp), &resp_len, 1000) && resp[0] == 0x00U;
    if (s_as608_mutex) xSemaphoreGiveRecursive(s_as608_mutex);
    return ok;
}
