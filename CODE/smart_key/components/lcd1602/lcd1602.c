#include "lcd1602.h"
#include <stdio.h>
#include <string.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "control_system.h"
#include "cloud_firebase.h"
#include "rc522.h"

/* Lay du lieu truc tiep tu cac module ngoai vi bang extern */
extern char     enter_password[];
extern int      lenght_password;
extern uint16_t current_finger_id;
extern uint8_t  current_uid[4];

static const char *TAG = "LCD1602";
static i2c_master_bus_handle_t i2c_bus = NULL;
static i2c_master_dev_handle_t lcd_device = NULL;
static bool ready = false;
static bool backlight_on = true;
static char last_line1[17] = "";
static char last_line2[17] = "";

/* ==================== TANG GIAO TIEP TRUYEN THONG (I2C0 - PCF8574) ==================== */

static uint8_t backlight_mask(void)
{
    return backlight_on ? 0x08U : 0x00U;
}

static void invalidate_cache(void)
{
    last_line1[0] = '\0';
    last_line2[0] = '\0';
}

static esp_err_t lcd_expander_write(uint8_t value)
{
    if (!lcd_device) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(lcd_device, &value, 1, 100);
}

static esp_err_t lcd_write_nibble(uint8_t nibble, bool rs)
{
    const uint8_t base = (uint8_t)((nibble & 0xF0U) | backlight_mask() | (rs ? 0x01U : 0U));
    const uint8_t pulse[] = {base, (uint8_t)(base | 0x04U), base};
    return i2c_master_transmit(lcd_device, pulse, sizeof(pulse), 100);
}

static esp_err_t lcd_send(uint8_t value, bool rs)
{
    esp_err_t err = lcd_write_nibble(value & 0xF0U, rs);
    if (err != ESP_OK) return err;
    return lcd_write_nibble((uint8_t)(value << 4U), rs);
}

static esp_err_t lcd_command(uint8_t command)
{
    esp_err_t err = lcd_send(command, false);
    if (command == 0x01U || command == 0x02U) {
        esp_rom_delay_us(2000); // pdMS_TO_TICKS(2) == 0 khi FREERTOS_HZ=100
    }
    return err;
}

/* ==================== TANG HAM CHUC NANG HE THONG ==================== */

esp_err_t lcd1602_init(gpio_num_t sda_pin, gpio_num_t scl_pin, uint8_t i2c_addr)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = sda_pin,
        .scl_io_num = scl_pin,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&bus_config, &i2c_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create I2C bus: %s", esp_err_to_name(err));
        return err;
    }

    // Tu do dia chi neu i2c_addr khong phan hoi (vi du mach PCF8574AT dung 0x3F)
    if (i2c_master_probe(i2c_bus, i2c_addr, 50) != ESP_OK) {
        uint8_t found = 0;
        for (uint8_t addr = 0x08U; addr <= 0x77U; addr++) {
            if (i2c_master_probe(i2c_bus, addr, 50) == ESP_OK) {
                found = addr;
                break;
            }
        }
        if (found == 0) {
            ESP_LOGE(TAG, "Khong tim thay LCD tren I2C (SDA=IO%d, SCL=IO%d)", sda_pin, scl_pin);
            return ESP_ERR_NOT_FOUND;
        }
        ESP_LOGW(TAG, "Dia chi 0x%02X khong phan hoi, tu chuyen sang 0x%02X", i2c_addr, found);
        i2c_addr = found;
    }

    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = i2c_addr,
        .scl_speed_hz = 100000,
    };
    err = i2c_master_bus_add_device(i2c_bus, &device_config, &lcd_device);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add LCD device: %s", esp_err_to_name(err));
        return err;
    }

    backlight_on = true;
    invalidate_cache();
    vTaskDelay(pdMS_TO_TICKS(50));
    err = lcd_expander_write(backlight_mask());
    if (err == ESP_OK) { vTaskDelay(pdMS_TO_TICKS(20)); err = lcd_write_nibble(0x30U, false); }
    if (err == ESP_OK) { esp_rom_delay_us(5000);        err = lcd_write_nibble(0x30U, false); }
    if (err == ESP_OK) { esp_rom_delay_us(200);         err = lcd_write_nibble(0x30U, false); }
    if (err == ESP_OK) { err = lcd_write_nibble(0x20U, false); }
    if (err == ESP_OK) { err = lcd_command(0x28U); }
    if (err == ESP_OK) { err = lcd_command(0x0CU); }
    if (err == ESP_OK) { err = lcd_command(0x06U); }
    if (err == ESP_OK) { err = lcd_command(0x01U); }

    ready = (err == ESP_OK);
    if (ready) {
        ESP_LOGI(TAG, "LCD1602 initialized successfully at address 0x%02X", i2c_addr);
    } else {
        ESP_LOGE(TAG, "LCD1602 initialization failed: %s", esp_err_to_name(err));
    }
    return err;
}

bool lcd1602_is_ready(void)
{
    return ready;
}

void lcd1602_clear(void)
{
    if (!ready) return;
    invalidate_cache();
    if (lcd_command(0x01U) != ESP_OK) ready = false;
}

void lcd1602_set_cursor(uint8_t row, uint8_t col)
{
    if (!ready) return;
    if (row > 1U) row = 1U;
    if (col > 15U) col = 15U;
    const uint8_t addr = (uint8_t)((row == 0U ? 0x80U : 0xC0U) + col);
    if (lcd_command(addr) != ESP_OK) ready = false;
}

void lcd1602_print(const char *text)
{
    if (!ready || !text) return;
    invalidate_cache();
    for (size_t i = 0; text[i] != '\0'; i++) {
        if (lcd_send((uint8_t)text[i], true) != ESP_OK) {
            ready = false;
            return;
        }
    }
}

void lcd1602_print_at(uint8_t row, uint8_t col, const char *text)
{
    if (!ready || !text) return;
    lcd1602_set_cursor(row, col);
    lcd1602_print(text);
}

void lcd1602_show(const char *line1, const char *line2)
{
    if (!ready) return;
    if (!line1) line1 = "";
    if (!line2) line2 = "";

    char buf1[17];
    char buf2[17];
    snprintf(buf1, sizeof(buf1), "%-16.16s", line1);
    snprintf(buf2, sizeof(buf2), "%-16.16s", line2);

    if (strcmp(buf1, last_line1) == 0 && strcmp(buf2, last_line2) == 0) {
        return;
    }

    const uint8_t row_addresses[] = {0x80U, 0xC0U};
    const char *lines[] = {buf1, buf2};
    for (size_t row = 0; row < 2; row++) {
        if (lcd_command(row_addresses[row]) != ESP_OK) {
            ready = false;
            return;
        }
        for (size_t col = 0; col < 16; col++) {
            if (lcd_send((uint8_t)lines[row][col], true) != ESP_OK) {
                ready = false;
                return;
            }
        }
    }
    memcpy(last_line1, buf1, sizeof(last_line1));
    memcpy(last_line2, buf2, sizeof(last_line2));
    cloud_firebase_mark_dirty();
}

void lcd1602_set_backlight(bool on)
{
    if (!ready) return;
    backlight_on = on;
    if (lcd_expander_write(backlight_mask()) != ESP_OK) ready = false;
}

void lcd1602_get_last_lines(char line1[17], char line2[17])
{
    if (line1) {
        memcpy(line1, last_line1, 16);
        line1[16] = '\0';
        for (int i = 15; i >= 0 && line1[i] == ' '; i--) line1[i] = '\0';
    }
    if (line2) {
        memcpy(line2, last_line2, 16);
        line2[16] = '\0';
        for (int i = 15; i >= 0 && line2[i] == ' '; i--) line2[i] = '\0';
    }
}

void lcd_task(void *arg)
{
    (void)arg;
    system_event_t evt;
    char line2[17];
    char uid_str[12];
    while (1)
    {
        if (xQueueReceive(lcd_queue, &evt, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        switch (evt) {
        case IDLE_EVENT: {
            ESP_LOGI(TAG, "IDLE_EVENT");
            int n = (lenght_password > 8) ? 8 : (lenght_password < 0 ? 0 : lenght_password);
            memset(line2, '*', (size_t)n);
            line2[n] = '\0';
            lcd1602_show("ENTER PASSWORD", line2);
            break;
        }

        case KEYPAD_EVENT: {
            ESP_LOGI(TAG, "KEYPAD_EVENT: pass=%s (len=%d)", enter_password, lenght_password);
            char stars[9] = "";
            int n = (lenght_password > 8) ? 8 : (lenght_password < 0 ? 0 : lenght_password);
            memset(stars, '*', (size_t)n);
            stars[n] = '\0';
            if (current_state == CHANGE_PASSWORD_STATE) {
                snprintf(line2, sizeof(line2), "NEWPASS:%s", stars);
                lcd1602_show("CHANGE PASSWORD:", line2);
            } else if (current_state == VERIFY_PASSWORD_STATE) {
                snprintf(line2, sizeof(line2), "%s", stars);
                lcd1602_show("VERIFY PASSWORD", line2);
            } else {
                snprintf(line2, sizeof(line2), "%s", stars);
                lcd1602_show("ENTER PASSWORD", line2);
            }
            break;
        }

        case CHANGE_PASSWORD_EVENT:
            ESP_LOGI(TAG, "CHANGE_PASSWORD_EVENT");
            lcd1602_show("CHANGE PASSWORD:", "NEWPASS:");
            break;

        case ADD_RFID_EVENT:
            ESP_LOGI(TAG, "ADD_RFID_EVENT");
            lcd1602_show("ADD RFID", "TAP YOUR CARD");
            break;

        case DELETE_RFID_EVENT:
            ESP_LOGI(TAG, "DELETE_RFID_EVENT");
            lcd1602_show("DELETE RFID", "TAP YOUR CARD");
            break;

        case ADD_FINGERPRINT_EVENT:
            ESP_LOGI(TAG, "ADD_FINGERPRINT_EVENT");
            lcd1602_show("ADD FINGERPRINT", "");
            break;

        case RFID_EVENT:
            rc522_uid_to_str(current_uid, uid_str);
            ESP_LOGI(TAG, "RFID_EVENT: UID=%s", uid_str);
            lcd1602_show("OPENED", "");
            break;

        case FINGERPRINT_EVENT:
            ESP_LOGI(TAG, "FINGERPRINT_EVENT: ID=%u", (unsigned)current_finger_id);
            lcd1602_show("OPENED", "");
            break;

        case VERIFY_DONE_EVENT:
            ESP_LOGI(TAG, "VERIFY_DONE_EVENT");
            lcd1602_show("OPENED", "");
            break;

        case CHANGE_PASSWORD_DONE_EVENT:
            ESP_LOGI(TAG, "CHANGE_PASSWORD_DONE_EVENT");
            lcd1602_show("PASSWORD CHANGED", "");
            break;

        case DUPLICATE_EVENT:
            ESP_LOGW(TAG, "DUPLICATE_EVENT");
            lcd1602_show("ALREADY EXISTS!", "TRY ANOTHER");
            break;

        case FINGERPRINT_STEP2_EVENT:
            ESP_LOGI(TAG, "FINGERPRINT_STEP2_EVENT");
            lcd1602_show("ADD FINGERPRINT", "PLACE FINGER #2");
            break;

        case CARD_NOT_FOUND_EVENT:
            ESP_LOGW(TAG, "CARD_NOT_FOUND_EVENT");
            lcd1602_show("CARD NOT FOUND", "");
            break;

        case INVALID_PASSWORD_EVENT:
            ESP_LOGW(TAG, "INVALID_PASSWORD_EVENT");
            lcd1602_show("INVALID PASS!", "NEED 4-8 DIGITS");
            break;

        case VERIFY_FAIL_EVENT:
            ESP_LOGW(TAG, "VERIFY_FAIL_EVENT");
            lcd1602_show("WRONG ID", "");
            break;

        case ADD_RFID_DONE_EVENT:
            rc522_uid_to_str(current_uid, uid_str);
            ESP_LOGI(TAG, "ADD_RFID_DONE_EVENT: UID=%s", uid_str);
            lcd1602_show("CARD ADDED", "");
            break;

        case DELETE_RFID_DONE_EVENT:
            rc522_uid_to_str(current_uid, uid_str);
            ESP_LOGI(TAG, "DELETE_RFID_DONE_EVENT: UID=%s", uid_str);
            lcd1602_show("CARD DELETED", "");
            break;

        case FINGERPRINT_DONE_EVENT:
            ESP_LOGI(TAG, "FINGERPRINT_DONE_EVENT: ID=%u", (unsigned)current_finger_id);
            lcd1602_show("FINGERPRINT ADDED", "");
            break;

        case DUAL_STEP2_PIN_EVENT:
            ESP_LOGI(TAG, "DUAL_STEP2_PIN_EVENT");
            lcd1602_show("STEP 1 OK", "ENTER PASSWORD");
            break;

        case DUAL_STEP2_FP_EVENT:
            ESP_LOGI(TAG, "DUAL_STEP2_FP_EVENT");
            lcd1602_show("STEP 1 OK", "PLACE FINGER");
            break;

        case DUAL_STEP2_RFID_EVENT:
            ESP_LOGI(TAG, "DUAL_STEP2_RFID_EVENT");
            lcd1602_show("STEP 1 OK", "TAP YOUR CARD");
            break;

        case LOCKOUT_EVENT:
            ESP_LOGW(TAG, "LOCKOUT_EVENT");
            lcd1602_show("SYSTEM LOCKED", "WAIT 30 SEC");
            break;

        case BLE_PAIRING_EVENT:
            ESP_LOGI(TAG, "BLE_PAIRING_EVENT");
            lcd1602_show("BLE PAIRING ON", "SmartDoor-S3");
            break;

        case WIFI_STATUS_EVENT: {
            sys_config_t cfg;
            control_system_get_config(&cfg);
            if (cloud_firebase_get_wifi_status(NULL, 0)) {
                ESP_LOGI(TAG, "WIFI_STATUS_EVENT: connected ssid=%s", cfg.wifi_ssid);
                lcd1602_show("WIFI: CONNECTED", cfg.wifi_ssid);
            } else if (cfg.wifi_ssid[0] != '\0') {
                ESP_LOGI(TAG, "WIFI_STATUS_EVENT: offline ssid=%s", cfg.wifi_ssid);
                lcd1602_show("WIFI: OFFLINE", cfg.wifi_ssid);
            } else {
                ESP_LOGI(TAG, "WIFI_STATUS_EVENT: no ssid");
                lcd1602_show("WIFI: NO SSID", "HOLD # 3S -> BLE");
            }
            break;
        }

        case SYSTEM_RESET_EVENT:
            ESP_LOGW(TAG, "SYSTEM_RESET_EVENT");
            lcd1602_show("RESETTING ESP...", "PLEASE WAIT");
            break;

        case REMOTE_UNLOCK_EVENT:
            ESP_LOGI(TAG, "REMOTE_UNLOCK_EVENT");
            lcd1602_show("REMOTE OPENED", "");
            break;

        default:
            break;
        }
    }
}
