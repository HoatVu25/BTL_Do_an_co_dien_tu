#include "keypad4x4.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

static const char *TAG = "KEYPAD4X4";
static gpio_num_t rows[4];
static gpio_num_t cols[4];

static const char keymap[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

esp_err_t keypad4x4_init(const gpio_num_t row_pins[4], const gpio_num_t col_pins[4])
{
    for (int i = 0; i < 4; i++) {
        rows[i] = row_pins[i];
        cols[i] = col_pins[i];
    }

    gpio_config_t row_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < 4; i++) {
        row_cfg.pin_bit_mask |= (1ULL << rows[i]);
    }
    esp_err_t err = gpio_config(&row_cfg);
    if (err != ESP_OK) return err;

    gpio_config_t col_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < 4; i++) {
        col_cfg.pin_bit_mask |= (1ULL << cols[i]);
    }
    err = gpio_config(&col_cfg);
    if (err != ESP_OK) return err;

    for (int i = 0; i < 4; i++) {
        gpio_set_level(rows[i], 1);
    }

    ESP_LOGI(TAG, "Keypad 4x4 initialized");
    return ESP_OK;
}

char keypad4x4_get_key(void)
{
    static bool key_latched = false;
    char key = '\0';

    for (int r = 0; r < 4 && key == '\0'; r++) {
        gpio_set_level(rows[r], 0);
        esp_rom_delay_us(1000);
        for (int c = 0; c < 4; c++) {
            if (gpio_get_level(cols[c]) == 0) {
                key = keymap[r][c];
                break;
            }
        }
        gpio_set_level(rows[r], 1);
    }

    if (key == '\0') {
        key_latched = false;
        return '\0';
    }
    if (key_latched) {
        return '\0';
    }
    key_latched = true;
    return key;
}
