#include "test_common.h"
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const gpio_num_t s_rows[4] = { TEST_KP_R1_GPIO, TEST_KP_R2_GPIO, TEST_KP_R3_GPIO, TEST_KP_R4_GPIO };
static const gpio_num_t s_cols[4] = { TEST_KP_C1_GPIO, TEST_KP_C2_GPIO, TEST_KP_C3_GPIO, TEST_KP_C4_GPIO };

static const char s_keymap[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

void run_test_keypad(void)
{
    gpio_config_t row_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config_t col_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    for (int i = 0; i < 4; i++) {
        row_cfg.pin_bit_mask |= (1ULL << s_rows[i]);
        col_cfg.pin_bit_mask |= (1ULL << s_cols[i]);
    }
    gpio_config(&row_cfg);
    gpio_config(&col_cfg);
    for (int i = 0; i < 4; i++) gpio_set_level(s_rows[i], 1);

    printf("\n================ [3] TEST BAN PHIM MA TRAN 4x4 ================\n");
    printf("Header J6:\n");
    printf("  Rows R1..R4 = GPIO %d, %d, %d, %d (J6 Pin 5..8)\n", s_rows[0], s_rows[1], s_rows[2], s_rows[3]);
    printf("  Cols C1..C4 = GPIO %d, %d, %d, %d (J6 Pin 1..4)\n", s_cols[0], s_cols[1], s_cols[2], s_cols[3]);
    printf("Hay bam tung phim (1..9, 0, A..D, *, #) de kiem tra thu tu phim.\n");
    printf("Nhan [q] tren Serial Monitor de quay lai Menu.\n");
    printf("===============================================================\n");

    bool latched = false;
    int release_cnt = 0;
    while (true) {
        int ch = console_read_char_nonblock();
        if (ch == 'q' || ch == 'Q') {
            printf("[KEYPAD] Thoat test ban phim.\n");
            return;
        }

        int hit_r = -1, hit_c = -1;
        for (int r = 0; r < 4 && hit_r < 0; r++) {
            gpio_set_level(s_rows[r], 0);
            esp_rom_delay_us(200);
            for (int c = 0; c < 4; c++) {
                if (gpio_get_level(s_cols[c]) == 0) {
                    hit_r = r;
                    hit_c = c;
                    break;
                }
            }
            gpio_set_level(s_rows[r], 1);
        }

        if (hit_r >= 0) {
            release_cnt = 0;
            if (!latched) {
                esp_rom_delay_us(15000);
                gpio_set_level(s_rows[hit_r], 0);
                esp_rom_delay_us(200);
                bool still_down = (gpio_get_level(s_cols[hit_c]) == 0);
                gpio_set_level(s_rows[hit_r], 1);
                if (still_down) {
                    latched = true;
                    printf("[KEYPAD] Phim = '%c'  |  Hang R%d (GPIO%d) x Cot C%d (GPIO%d)\n",
                           s_keymap[hit_r][hit_c], hit_r + 1, s_rows[hit_r], hit_c + 1, s_cols[hit_c]);
                }
            }
        } else if (++release_cnt >= 2) {
            latched = false;
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
