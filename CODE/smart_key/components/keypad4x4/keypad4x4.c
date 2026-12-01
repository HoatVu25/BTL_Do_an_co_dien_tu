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

static char scan_matrix(int *out_row, int *out_col)
{
    for (int r = 0; r < 4; r++) {
        gpio_set_level(rows[r], 0);
        esp_rom_delay_us(200);
        for (int c = 0; c < 4; c++) {
            if (gpio_get_level(cols[c]) == 0) {
                gpio_set_level(rows[r], 1);
                if (out_row) *out_row = r;
                if (out_col) *out_col = c;
                return keymap[r][c];
            }
        }
        gpio_set_level(rows[r], 1);
    }
    return '\0';
}

char keypad4x4_get_key_pos(int *row, int *col)
{
    static bool key_latched = false;
    static int release_cnt = 0;
    int r = -1, c = -1;
    char key = scan_matrix(&r, &c);

    if (key == '\0') {
        if (++release_cnt >= 2) {
            key_latched = false;
        }
        return '\0';
    }
    release_cnt = 0;
    if (key_latched) {
        return '\0';
    }

    /* Chống dội phím cơ học 15ms */
    esp_rom_delay_us(15000);
    int r2 = -1, c2 = -1;
    if (scan_matrix(&r2, &c2) != key) {
        return '\0';
    }

    key_latched = true;
    if (row) *row = r;
    if (col) *col = c;
    return key;
}

char keypad4x4_get_key(void)
{
    return keypad4x4_get_key_pos(NULL, NULL);
}
