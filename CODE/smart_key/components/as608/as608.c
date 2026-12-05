#include "as608.h"
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "control_system.h"
#include "cloud_firebase.h"

static const char *TAG = "AS608";
#define AS608_UART UART_NUM_1
#define BUF_SIZE   256

static bool s_uart_installed = false;
static bool s_ready = false;

/* ==================== TANG GIAO TIEP TRUYEN THONG (UART1) ==================== */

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
        int cnt = uart_read_bytes(AS608_UART, &rx[rcv], sizeof(rx) - rcv, pdMS_TO_TICKS(30));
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

static bool as608_search_captured(uint16_t *finger_id)
{
    const uint8_t conv[] = {0x02U, 0x01U};
    const uint8_t srch[] = {0x04U, 0x01U, 0x00U, 0x00U, 0x00U, 0xA3U}; // Quet ID 0..162
    uint8_t resp[8];
    size_t resp_len = 0;

    if (!as608_cmd(conv, sizeof(conv), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        return false;
    }
    if (!as608_cmd(srch, sizeof(srch), resp, sizeof(resp), &resp_len, 800) ||
        resp_len < 5 || resp[0] != 0x00U) {
        return false;
    }

    const uint16_t matched_id = (uint16_t)(((uint16_t)resp[1] << 8U) | resp[2]);
    const uint16_t score = (uint16_t)(((uint16_t)resp[3] << 8U) | resp[4]);
    if (finger_id) *finger_id = matched_id;
    ESP_LOGI(TAG, "Tim thay van tay: ID=%u, score=%u", (unsigned)matched_id, (unsigned)score);
    return true;
}

/* ==================== TANG HAM CHUC NANG HE THONG ==================== */

esp_err_t as608_init(gpio_num_t rx_pin, gpio_num_t tx_pin)
{
    const uart_config_t uart_config = {
        .baud_rate = 57600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_driver_install(AS608_UART, BUF_SIZE, 0, 0, NULL, 0);
    if (err != ESP_OK) return err;

    err = uart_param_config(AS608_UART, &uart_config);
    if (err != ESP_OK) return err;

    err = uart_set_pin(AS608_UART, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    s_uart_installed = true;
    s_ready = false;
    ESP_LOGI(TAG, "AS608 initialized on UART1 (RX=%d, TX=%d)", rx_pin, tx_pin);
    vTaskDelay(pdMS_TO_TICKS(500)); // Cho AS608 on dinh sau khi cap nguon

    for (int attempt = 0; attempt < 3; attempt++) {
        if (as608_check_connection()) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }

    if (s_ready) {
        ESP_LOGI(TAG, "AS608 ket noi OK (VfyPwd thanh cong)");
    } else {
        ESP_LOGW(TAG, "AS608 khong phan hoi VfyPwd (kiem tra nguon, day TX/RX, baud 57600)");
    }
    return ESP_OK;
}

bool as608_is_ready(void)
{
    return s_ready;
}

bool as608_check_connection(void)
{
    if (s_ready) return true;
    if (!s_uart_installed) return false;

    const uint8_t vfy_pwd[] = {0x13U, 0x00U, 0x00U, 0x00U, 0x00U};
    uint8_t resp[8];
    size_t resp_len = 0;
    if (as608_cmd(vfy_pwd, sizeof(vfy_pwd), resp, sizeof(resp), &resp_len, 400) &&
        resp_len >= 1 && resp[0] == 0x00U) {
        s_ready = true;
        return true;
    }
    return false;
}

bool as608_wait_finger(bool present, uint32_t timeout_ms)
{
    const uint8_t cap[] = {0x01U};
    uint8_t resp[8];
    size_t resp_len = 0;
    const TickType_t start = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(timeout_ms);

    do {
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp_len >= 1) {
            s_ready = true;
            if (present && resp[0] == 0x00U) return true;
            if (!present && resp[0] == 0x02U) return true;
        }
        if (timeout_ms == 0) break;
        vTaskDelay(pdMS_TO_TICKS(100));
    } while ((xTaskGetTickCount() - start) < limit);

    return false;
}

bool as608_enroll(uint16_t finger_id)
{
    const uint8_t conv1[] = {0x02U, 0x01U};
    const uint8_t conv2[] = {0x02U, 0x02U};
    const uint8_t reg[] = {0x05U};
    const uint8_t store[] = {0x06U, 0x01U, (uint8_t)(finger_id >> 8U), (uint8_t)finger_id};
    uint8_t resp[8];
    size_t resp_len = 0;

    ESP_LOGI(TAG, "Them van tay ID=%u: Dat ngon tay lan 1...", (unsigned)finger_id);
    if (!as608_wait_finger(true, 15000)) {
        ESP_LOGW(TAG, "Het thoi gian cho ngon tay lan 1");
        return false;
    }
    if (!as608_cmd(conv1, sizeof(conv1), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        ESP_LOGW(TAG, "Loi xu ly anh lan 1 (code=0x%02X)", resp_len ? resp[0] : 0xFFU);
        return false;
    }

    ESP_LOGI(TAG, "Nhac ngon tay ra...");
    vTaskDelay(pdMS_TO_TICKS(500));
    if (!as608_wait_finger(false, 10000)) {
        ESP_LOGW(TAG, "Chua nhac ngon tay ra");
        return false;
    }

    ESP_LOGI(TAG, "Dat lai cung ngon tay lan 2...");
    if (!as608_wait_finger(true, 15000)) {
        ESP_LOGW(TAG, "Het thoi gian cho ngon tay lan 2");
        return false;
    }
    if (!as608_cmd(conv2, sizeof(conv2), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        ESP_LOGW(TAG, "Loi xu ly anh lan 2 (code=0x%02X)", resp_len ? resp[0] : 0xFFU);
        return false;
    }

    if (!as608_cmd(reg, sizeof(reg), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        ESP_LOGW(TAG, "2 lan quet khong khop (code=0x%02X)", resp_len ? resp[0] : 0xFFU);
        return false;
    }

    if (!as608_cmd(store, sizeof(store), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        ESP_LOGW(TAG, "Loi luu van tay ID=%u (code=0x%02X)", (unsigned)finger_id, resp_len ? resp[0] : 0xFFU);
        return false;
    }

    ESP_LOGI(TAG, "Them van tay thanh cong! ID=%u", (unsigned)finger_id);
    as608_wait_finger(false, 5000);
    return true;
}

bool as608_identify(uint16_t *finger_id, uint32_t timeout_ms)
{
    if (finger_id) *finger_id = 0;
    if (!as608_wait_finger(true, timeout_ms)) return false;
    return as608_search_captured(finger_id);
}

bool as608_poll_identify(uint16_t *finger_id, bool *finger_present)
{
    if (finger_id) *finger_id = 0;
    if (finger_present) *finger_present = false;

    const uint8_t cap[] = {0x01U};
    uint8_t resp[8];
    size_t resp_len = 0;

    if (!as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 350) || resp_len < 1) {
        return false;
    }
    s_ready = true;
    if (resp[0] != 0x00U) {
        return false; // 0x02 = chua co ngon tay
    }

    if (finger_present) *finger_present = true;
    return as608_search_captured(finger_id);
}

bool as608_delete(uint16_t finger_id)
{
    const uint8_t del[] = {0x0CU, (uint8_t)(finger_id >> 8U), (uint8_t)finger_id, 0x00U, 0x01U};
    uint8_t resp[8];
    size_t resp_len = 0;
    return as608_cmd(del, sizeof(del), resp, sizeof(resp), &resp_len, 600) &&
           resp_len >= 1 && resp[0] == 0x00U;
}

bool as608_empty(void)
{
    const uint8_t cmd[] = {0x0DU};
    uint8_t resp[8];
    size_t resp_len = 0;
    return as608_cmd(cmd, sizeof(cmd), resp, sizeof(resp), &resp_len, 1000) &&
           resp_len >= 1 && resp[0] == 0x00U;
}

int as608_get_count(void)
{
    const uint8_t cmd[] = {0x1DU};
    uint8_t resp[8];
    size_t resp_len = 0;
    if (!as608_cmd(cmd, sizeof(cmd), resp, sizeof(resp), &resp_len, 500) ||
        resp_len < 3 || resp[0] != 0x00U) {
        return -1;
    }
    return (int)(((uint16_t)resp[1] << 8U) | resp[2]);
}

bool as608_read_index_table(uint8_t bitmap[32])
{
    if (!bitmap || !s_ready) return false;
    const uint8_t cmd[] = {0x1FU, 0x00U}; // Page 0: ID 0..255
    uint8_t resp[40];
    size_t resp_len = 0;
    if (!as608_cmd(cmd, sizeof(cmd), resp, sizeof(resp), &resp_len, 800) ||
        resp_len < 33 || resp[0] != 0x00U) {
        return false;
    }
    memcpy(bitmap, &resp[1], 32);
    return true;
}

static bool as608_wait_finger_in_state(bool present, uint32_t timeout_ms, system_state_t expected_state)
{
    const uint8_t cap[] = {0x01U};
    uint8_t resp[8];
    size_t resp_len = 0;
    const TickType_t start = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(timeout_ms);

    do {
        if (current_state != expected_state) return false;
        if (as608_cmd(cap, sizeof(cap), resp, sizeof(resp), &resp_len, 400) && resp_len >= 1) {
            s_ready = true;
            if (present && resp[0] == 0x00U) return true;
            if (!present && resp[0] == 0x02U) return true;
        }
        if (timeout_ms == 0) break;
        vTaskDelay(pdMS_TO_TICKS(100));
    } while ((xTaskGetTickCount() - start) < limit);

    return false;
}

/* Tra ve: 0 = thanh cong, -1 = van tay da ton tai (ghi ID vao *dup_id_out), -2 = loi / huy */
static int as608_enroll_no_dup(uint16_t finger_id, double req_id, const char *name, uint16_t *dup_id_out)
{
    const uint8_t conv1[] = {0x02U, 0x01U};
    const uint8_t srch[]  = {0x04U, 0x01U, 0x00U, 0x00U, 0x00U, 0xA3U};
    const uint8_t conv2[] = {0x02U, 0x02U};
    const uint8_t reg[]   = {0x05U};
    const uint8_t store[] = {0x06U, 0x01U, (uint8_t)(finger_id >> 8U), (uint8_t)finger_id};
    uint8_t resp[8];
    size_t resp_len = 0;

    ESP_LOGI(TAG, "Them van tay ID=%u: Dat ngon tay lan 1...", (unsigned)finger_id);
    if (!as608_wait_finger_in_state(true, 20000, ADD_FINGERPRINT_STATE)) return -2;
    if (!as608_cmd(conv1, sizeof(conv1), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        return -2;
    }

    /* Kiem tra van tay da ton tai trong Flash truoc khi dang ky */
    if (as608_cmd(srch, sizeof(srch), resp, sizeof(resp), &resp_len, 800) &&
        resp_len >= 5 && resp[0] == 0x00U) {
        uint16_t dup_id = (uint16_t)(((uint16_t)resp[1] << 8U) | resp[2]);
        if (dup_id_out) *dup_id_out = dup_id;
        ESP_LOGW(TAG, "Van tay da ton tai tai ID=%u", (unsigned)dup_id);
        as608_wait_finger_in_state(false, 5000, ADD_FINGERPRINT_STATE);
        return -1;
    }

    vTaskDelay(pdMS_TO_TICKS(500));
    if (!as608_wait_finger_in_state(false, 10000, ADD_FINGERPRINT_STATE)) return -2;

    system_event_t step2 = FINGERPRINT_STEP2_EVENT;
    xQueueSend(system_queue, &step2, 0);
    if (req_id > 0) {
        cloud_firebase_set_fp_job(req_id, "waiting_finger_2", finger_id, name,
                                  "Buoc 2/2: Nang tay va dat lai ngon tay lan 2...", false, true);
    }

    if (!as608_wait_finger_in_state(true, 20000, ADD_FINGERPRINT_STATE)) return -2;
    if (!as608_cmd(conv2, sizeof(conv2), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        return -2;
    }
    if (!as608_cmd(reg, sizeof(reg), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        return -2;
    }
    if (!as608_cmd(store, sizeof(store), resp, sizeof(resp), &resp_len, 600) ||
        resp_len < 1 || resp[0] != 0x00U) {
        return -2;
    }

    ESP_LOGI(TAG, "Them van tay thanh cong! ID=%u", (unsigned)finger_id);
    as608_wait_finger_in_state(false, 5000, ADD_FINGERPRINT_STATE);
    return 0;
}

uint16_t current_finger_id = 0;

static volatile bool     s_remote_enroll_active  = false;
static volatile double   s_remote_enroll_req_id  = 0;
static volatile uint16_t s_remote_enroll_id      = 0;
static char              s_remote_enroll_name[32] = "";
static volatile bool     s_remote_delete_pending = false;
static volatile uint16_t s_remote_delete_id      = 0;

void as608_set_remote_enroll(double req_id, uint16_t id, const char *name)
{
    s_remote_enroll_req_id = req_id;
    s_remote_enroll_id = id;
    strncpy(s_remote_enroll_name, (name && name[0]) ? name : "", sizeof(s_remote_enroll_name) - 1);
    s_remote_enroll_name[sizeof(s_remote_enroll_name) - 1] = '\0';
    s_remote_enroll_active = true;
}

void as608_request_remote_delete(uint16_t id)
{
    s_remote_delete_id = id;
    s_remote_delete_pending = true;
}

void fingerprint_task(void *arg)
{
    (void)arg;
    system_event_t evt;
    bool finger_present = false;
    bool prev_present = false;

    while (1)
    {
        if (!as608_is_ready()) {
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }

        if (s_remote_delete_pending) {
            uint16_t del_id = s_remote_delete_id;
            s_remote_delete_pending = false;
            bool ok = as608_delete(del_id);
            ESP_LOGI(TAG, "Remote delete FP ID=%u: %s", (unsigned)del_id, ok ? "OK" : "FAIL");
            control_system_on_fp_deleted(del_id);
        }

        if (current_state == ADD_FINGERPRINT_STATE) {
            char enroll_name[32] = "";
            double req_id = 0;
            if (s_remote_enroll_active) {
                req_id = s_remote_enroll_req_id;
                current_finger_id = s_remote_enroll_id;
                strncpy(enroll_name, s_remote_enroll_name, sizeof(enroll_name) - 1);
                s_remote_enroll_active = false;
            } else {
                int count = as608_get_count();
                current_finger_id = (count >= 0) ? (uint16_t)(count + 1) : 1;
            }
            if (enroll_name[0] == '\0') {
                snprintf(enroll_name, sizeof(enroll_name), "Van tay #%u", (unsigned)current_finger_id);
            }

            if (req_id > 0) {
                cloud_firebase_set_fp_job(req_id, "waiting_finger_1", current_finger_id, enroll_name,
                                          "Buoc 1/2: Dat ngon tay len cam bien...", false, true);
            }
            uint16_t dup_id = 0;
            int res = as608_enroll_no_dup(current_finger_id, req_id, enroll_name, &dup_id);
            if (current_state != ADD_FINGERPRINT_STATE) {
                if (req_id > 0) {
                    cloud_firebase_set_fp_job(req_id, "cancelled", current_finger_id, enroll_name,
                                              "Da huy dang ky van tay", true, false);
                }
                continue;
            }
            if (res == 0) {
                control_system_on_fp_enrolled(current_finger_id, enroll_name);
                if (req_id > 0) {
                    char ok_msg[80];
                    snprintf(ok_msg, sizeof(ok_msg), "Dang ky thanh cong ID #%u (%s)!",
                             (unsigned)current_finger_id, enroll_name);
                    cloud_firebase_set_fp_job(req_id, "done", current_finger_id, enroll_name,
                                              ok_msg, true, true);
                }
                evt = FINGERPRINT_DONE_EVENT;
            } else if (res == -1) {
                if (req_id > 0) {
                    char msg[64];
                    snprintf(msg, sizeof(msg), "Van tay nay da ton tai o ID #%u!", (unsigned)dup_id);
                    cloud_firebase_set_fp_job(req_id, "duplicate", dup_id, enroll_name,
                                              msg, true, false);
                }
                evt = DUPLICATE_EVENT;
            } else {
                if (req_id > 0) {
                    cloud_firebase_set_fp_job(req_id, "timeout", current_finger_id, enroll_name,
                                              "Het thoi gian hoac quet loi, vui long thu lai!", true, false);
                }
                evt = VERIFY_FAIL_EVENT;
            }
            prev_present = true;
            xQueueSend(system_queue, &evt, portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        if (current_state == VERIFY_STATE && !control_system_is_locked_out()) {
            bool matched = as608_poll_identify(&current_finger_id, &finger_present);
            if (finger_present && !prev_present) {
                prev_present = true;
                evt = matched ? FINGERPRINT_EVENT : VERIFY_FAIL_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            } else if (!finger_present) {
                prev_present = false;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(300));
    }
}