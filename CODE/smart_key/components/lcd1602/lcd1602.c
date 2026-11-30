#include "lcd1602.h"
#include <stdio.h>
#include <string.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "LCD1602";
static i2c_master_bus_handle_t i2c_bus = NULL;
static i2c_master_dev_handle_t lcd_device = NULL;
static bool ready = false;
static char last_line1[17] = "";
static char last_line2[17] = "";

static esp_err_t lcd_expander_write(uint8_t value)
{
    if (!lcd_device) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(lcd_device, &value, 1, 100);
}

static esp_err_t lcd_write_nibble(uint8_t nibble, bool rs)
{
    const uint8_t base = (uint8_t)((nibble & 0xF0U) | 0x08U | (rs ? 0x01U : 0U));
    const uint8_t pulse[] = {base | 0x04U, base};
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
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return err;
}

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

    vTaskDelay(pdMS_TO_TICKS(50));
    err = lcd_expander_write(0x08U);
    if (err == ESP_OK) { vTaskDelay(pdMS_TO_TICKS(20)); err = lcd_write_nibble(0x30U, false); }
    if (err == ESP_OK) { vTaskDelay(pdMS_TO_TICKS(5));  err = lcd_write_nibble(0x30U, false); }
    if (err == ESP_OK) { esp_rom_delay_us(150);         err = lcd_write_nibble(0x30U, false); }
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
}

bool lcd1602_is_ready(void)
{
    return ready;
}
