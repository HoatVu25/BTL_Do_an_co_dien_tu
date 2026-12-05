#include "rc522.h"
#include <stdio.h>
#include <string.h>
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "control_system.h"
#include "cloud_firebase.h"

static const char *TAG = "RC522";
static spi_device_handle_t spi_dev = NULL;
static bool s_ready = false;

/* ==================== TANG GIAO TIEP TRUYEN THONG (SPI2) ==================== */

static esp_err_t rc522_write_reg(uint8_t addr, uint8_t val)
{
    const uint8_t tx[] = {(uint8_t)((addr << 1U) & 0x7EU), val};
    spi_transaction_t t = {
        .length = sizeof(tx) * 8,
        .tx_buffer = tx,
    };
    return spi_device_transmit(spi_dev, &t);
}

static esp_err_t rc522_read_reg(uint8_t addr, uint8_t *val)
{
    const uint8_t tx[] = {(uint8_t)(((addr << 1U) & 0x7EU) | 0x80U), 0};
    uint8_t rx[2] = {0};
    spi_transaction_t t = {
        .length = sizeof(tx) * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    esp_err_t err = spi_device_transmit(spi_dev, &t);
    if (err == ESP_OK)
    {
        *val = rx[1];
    }
    return err;
}

static esp_err_t rc522_communicate(uint8_t cmd, const uint8_t *tx_data, size_t tx_len,
                                   uint8_t bit_framing,
                                   uint8_t *rx_data, size_t rx_cap, size_t *rx_len)
{
    *rx_len = 0;
    rc522_write_reg(0x01U, 0x00U); // Idle
    rc522_write_reg(0x04U, 0x7FU); // Clear all ComIrqReg flags
    rc522_write_reg(0x0AU, 0x80U); // Flush FIFO

    for (size_t i = 0; i < tx_len; i++)
    {
        rc522_write_reg(0x09U, tx_data[i]);
    }
    rc522_write_reg(0x0DU, bit_framing);
    rc522_write_reg(0x01U, cmd);
    if (cmd == 0x0CU)
    {
        rc522_write_reg(0x0DU, (uint8_t)(bit_framing | 0x80U)); // StartSend + keep TxLastBits
    }

    uint8_t irq = 0;
    for (int poll = 0; poll < 300; poll++)
    {
        if (rc522_read_reg(0x04U, &irq) != ESP_OK || (irq & 0x31U) != 0)
        {
            break;
        }
        esp_rom_delay_us(100);
    }
    rc522_write_reg(0x0DU, bit_framing); // Clear StartSend

    if ((irq & 0x30U) == 0)
    {
        return ESP_ERR_NOT_FOUND;
    }

    uint8_t err_reg = 0;
    if (rc522_read_reg(0x06U, &err_reg) != ESP_OK || (err_reg & 0x1BU) != 0)
    {
        return ESP_ERR_INVALID_RESPONSE;
    }

    uint8_t fifo_lvl = 0;
    if (rc522_read_reg(0x0AU, &fifo_lvl) != ESP_OK)
    {
        return ESP_ERR_INVALID_SIZE;
    }
    fifo_lvl &= 0x7FU;
    if (fifo_lvl > rx_cap)
    {
        return ESP_ERR_INVALID_SIZE;
    }

    for (size_t i = 0; i < fifo_lvl; i++)
    {
        rc522_read_reg(0x09U, &rx_data[i]);
    }
    *rx_len = fifo_lvl;
    return ESP_OK;
}

static void rc522_setup_chip(uint8_t version)
{
    rc522_write_reg(0x12U, 0x00U); // TxModeReg: 106 kbps, CRC off
    rc522_write_reg(0x13U, 0x00U); // RxModeReg: 106 kbps, CRC off
    rc522_write_reg(0x24U, 0x26U); // ModWidthReg
    rc522_write_reg(0x2AU, 0x8DU);
    rc522_write_reg(0x2BU, 0x3EU);
    rc522_write_reg(0x2DU, 0x1EU);
    rc522_write_reg(0x2CU, 0x00U);
    rc522_write_reg(0x15U, 0x40U);
    rc522_write_reg(0x11U, 0x3DU);

    uint8_t tx_ctrl = 0;
    if (rc522_read_reg(0x14U, &tx_ctrl) == ESP_OK)
    {
        rc522_write_reg(0x14U, tx_ctrl | 0x03U);
    }

    s_ready = true;
    ESP_LOGI(TAG, "RC522 initialized (version: 0x%02X)", version);
}

/* ==================== TANG HAM CHUC NANG HE THONG ==================== */

esp_err_t rc522_init(gpio_num_t cs_pin, gpio_num_t mosi_pin, gpio_num_t sck_pin,
                     gpio_num_t miso_pin, gpio_num_t rst_pin)
{
    s_ready = false;

    gpio_config_t rst_cfg = {
        .pin_bit_mask = 1ULL << rst_pin,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&rst_cfg);
    if (err != ESP_OK)
        return err;

    gpio_set_level(rst_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(rst_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    const spi_bus_config_t bus_cfg = {
        .mosi_io_num = mosi_pin,
        .miso_io_num = miso_pin,
        .sclk_io_num = sck_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 16,
    };
    err = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_DISABLED);
    if (err != ESP_OK)
        return err;

    const spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = cs_pin,
        .queue_size = 1,
    };
    err = spi_bus_add_device(SPI2_HOST, &dev_cfg, &spi_dev);
    if (err != ESP_OK)
        return err;

    if (!rc522_check_connection())
    {
        ESP_LOGE(TAG, "RC522 search failed");
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}

bool rc522_is_ready(void)
{
    return s_ready;
}

bool rc522_check_connection(void)
{
    if (s_ready)
        return true;
    if (!spi_dev)
        return false;

    uint8_t version = 0;
    if (rc522_read_reg(0x37U, &version) != ESP_OK || version == 0x00U || version == 0xFFU)
    {
        return false;
    }
    rc522_setup_chip(version);
    return true;
}

bool rc522_read_uid(uint8_t uid[4])
{
    if (!s_ready || !uid)
        return false;

    const uint8_t req[] = {0x26U};
    const uint8_t anticoll[] = {0x93U, 0x20U};
    uint8_t rx[5];
    size_t rx_len = 0;

    if (rc522_communicate(0x0CU, req, sizeof(req), 0x07U, rx, sizeof(rx), &rx_len) != ESP_OK ||
        rx_len != 2)
    {
        return false;
    }

    rc522_write_reg(0x0EU, 0x00U); // Clear ValuesAfterColl before anticollision
    if (rc522_communicate(0x0CU, anticoll, sizeof(anticoll), 0x00U, rx, sizeof(rx), &rx_len) != ESP_OK ||
        rx_len != sizeof(rx))
    {
        return false;
    }

    if ((uint8_t)(rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4])
    {
        return false;
    }

    memcpy(uid, rx, 4);
    return true;
}

bool rc522_uid_match(const uint8_t uid[4], const uint8_t allowed[][4], size_t count)
{
    if (!uid || !allowed || count == 0)
        return false;
    for (size_t i = 0; i < count; i++)
    {
        if (memcmp(uid, allowed[i], 4) == 0)
        {
            return true;
        }
    }
    return false;
}

void rc522_uid_to_str(const uint8_t uid[4], char out[12])
{
    if (!uid || !out)
        return;
    snprintf(out, 12, "%02X:%02X:%02X:%02X", uid[0], uid[1], uid[2], uid[3]);
}

static bool rc522_wait_new_card(uint8_t uid[4], bool *prev_valid,
                                uint8_t prev_uid[4], int *miss_cnt,
                                system_state_t expected_state, uint32_t timeout_ms)
{
    const TickType_t start = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(timeout_ms);

    while ((xTaskGetTickCount() - start) < limit && current_state == expected_state)
    {
        if (rc522_read_uid(uid))
        {
            *miss_cnt = 0;
            if (!(*prev_valid) || memcmp(uid, prev_uid, 4) != 0)
            {
                memcpy(prev_uid, uid, 4);
                *prev_valid = true;
                return true;
            }
        }
        else if (++(*miss_cnt) >= 2)
        {
            *prev_valid = false;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    return false;
}

uint8_t current_uid[4] = {0};

static volatile double s_remote_rfid_req_id = 0;
static char            s_remote_rfid_name[32] = "";

void rc522_set_remote_scan_add(double req_id, const char *name)
{
    s_remote_rfid_req_id = req_id;
    strncpy(s_remote_rfid_name, (name && name[0]) ? name : "", sizeof(s_remote_rfid_name) - 1);
    s_remote_rfid_name[sizeof(s_remote_rfid_name) - 1] = '\0';
}

void rfid_task(void *arg)
{
    (void)arg;
    system_event_t evt;
    uint8_t prev_uid[4] = {0};
    bool prev_valid = false;
    int miss_cnt = 0;

    while (1)
    {
        if (!rc522_is_ready())
        {
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }

        system_state_t st = current_state;
        if (st == ADD_RFID_STATE)
        {
            prev_valid = false;
            miss_cnt = 0;
            bool got_card = rc522_wait_new_card(current_uid, &prev_valid, prev_uid,
                                                &miss_cnt, ADD_RFID_STATE, 15000);
            if (current_state != ADD_RFID_STATE)
            {
                continue; // Da huy bang phim '*'
            }
            if (!got_card)
            {
                evt = VERIFY_FAIL_EVENT;
            }
            else
            {
                int res = control_system_add_rfid(current_uid);
                if (res == 0)
                {
                    evt = ADD_RFID_DONE_EVENT;
                }
                else if (res == -1)
                {
                    evt = DUPLICATE_EVENT;
                }
                else
                {
                    evt = VERIFY_FAIL_EVENT;
                }
            }
            xQueueSend(system_queue, &evt, portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        if (st == DELETE_RFID_STATE)
        {
            prev_valid = false;
            miss_cnt = 0;
            bool got_card = rc522_wait_new_card(current_uid, &prev_valid, prev_uid,
                                                &miss_cnt, DELETE_RFID_STATE, 15000);
            if (current_state != DELETE_RFID_STATE)
            {
                continue; // Da huy bang phim '*'
            }
            if (!got_card)
            {
                evt = VERIFY_FAIL_EVENT;
            }
            else if (control_system_delete_rfid(current_uid) == 0)
            {
                evt = DELETE_RFID_DONE_EVENT;
            }
            else
            {
                evt = CARD_NOT_FOUND_EVENT;
            }
            xQueueSend(system_queue, &evt, portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        if (st == RFID_LEARN_STATE)
        {
            double req_id = s_remote_rfid_req_id;
            char scan_name[32] = "";
            strncpy(scan_name, s_remote_rfid_name, sizeof(scan_name) - 1);
            prev_valid = false;
            miss_cnt = 0;
            bool got_card = rc522_wait_new_card(current_uid, &prev_valid, prev_uid,
                                                &miss_cnt, RFID_LEARN_STATE, 20000);
            if (current_state != RFID_LEARN_STATE)
            {
                if (req_id > 0) {
                    cloud_firebase_set_rfid_job(req_id, "cancelled", "", scan_name,
                                                "Da huy quet the RFID", true, false);
                }
                continue; // Da huy tu Web hoac phim '*'
            }
            if (!got_card)
            {
                if (req_id > 0) {
                    cloud_firebase_set_rfid_job(req_id, "timeout", "", scan_name,
                                                "Het thoi gian cho quet the (20s)!", true, false);
                }
                evt = VERIFY_FAIL_EVENT;
            }
            else
            {
                char uid_str[12];
                rc522_uid_to_str(current_uid, uid_str);
                int res = control_system_add_rfid_named(current_uid, scan_name);
                if (res == 0)
                {
                    char ok_msg[80];
                    snprintf(ok_msg, sizeof(ok_msg), "Da them the %s thanh cong!", uid_str);
                    if (req_id > 0) {
                        cloud_firebase_set_rfid_job(req_id, "done", uid_str, scan_name,
                                                    ok_msg, true, true);
                    }
                    evt = ADD_RFID_DONE_EVENT;
                }
                else if (res == -1)
                {
                    char dup_msg[80];
                    snprintf(dup_msg, sizeof(dup_msg), "The %s da ton tai trong he thong!", uid_str);
                    if (req_id > 0) {
                        cloud_firebase_set_rfid_job(req_id, "duplicate", uid_str, scan_name,
                                                    dup_msg, true, false);
                    }
                    evt = DUPLICATE_EVENT;
                }
                else
                {
                    if (req_id > 0) {
                        cloud_firebase_set_rfid_job(req_id, "error", uid_str, scan_name,
                                                    "Bo nho the RFID da day (toi da 20 the)!", true, false);
                    }
                    evt = VERIFY_FAIL_EVENT;
                }
            }
            xQueueSend(system_queue, &evt, portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        if (st == VERIFY_STATE && !control_system_is_locked_out())
        {
            if (rc522_read_uid(current_uid))
            {
                miss_cnt = 0;
                if (!prev_valid || memcmp(current_uid, prev_uid, 4) != 0)
                {
                    memcpy(prev_uid, current_uid, 4);
                    prev_valid = true;

                    evt = control_system_check_rfid(current_uid) ? RFID_EVENT : VERIFY_FAIL_EVENT;
                    xQueueSend(system_queue, &evt, portMAX_DELAY);
                }
            }
            else if (++miss_cnt >= 2)
            {
                prev_valid = false;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(250));
    }
}