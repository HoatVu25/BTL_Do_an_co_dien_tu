#include "test_common.h"
#include <stdio.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void lock_init_safe(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << TEST_LOCK_GPIO),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    gpio_set_level(TEST_LOCK_GPIO, 0);
}

void run_test_lock(void)
{
    lock_init_safe();

    printf("\n================ [1] TEST KHOA CHOT LY-03 12VDC ================\n");
    printf("Pin PCB: GPIO%d -> R1(100R) -> Q1(AO3400A) -> J8(Lock 12V)\n", TEST_LOCK_GPIO);
    printf("Lenh dieu khien:\n");
    printf("  [1] Kich MO chot 2 giay roi tu nha (an toan cuon day)\n");
    printf("  [2] Test chu ky dong/mo 3 lan (mo 1.5s, nghi 2s)\n");
    printf("  [q] Ngat khoa (LOW) va quay lai Menu\n");
    printf("================================================================\n");

    while (true) {
        int ch = console_read_char_nonblock();
        if (ch == 'q' || ch == 'Q') {
            gpio_set_level(TEST_LOCK_GPIO, 0);
            printf("[LOCK] Da tat GPIO%d = LOW. Quay lai menu.\n", TEST_LOCK_GPIO);
            return;
        }
        if (ch == '1') {
            printf("[LOCK] -> GPIO%d = HIGH (MO CHOT LY-03 trong 2 giay)...\n", TEST_LOCK_GPIO);
            gpio_set_level(TEST_LOCK_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(2000));
            gpio_set_level(TEST_LOCK_GPIO, 0);
            printf("[LOCK] -> GPIO%d = LOW  (DA NHA CHOT - KHOA)\n", TEST_LOCK_GPIO);
        } else if (ch == '2') {
            for (int i = 1; i <= 3; i++) {
                printf("[LOCK] Chu ky %d/3: MO (1.5s)...\n", i);
                gpio_set_level(TEST_LOCK_GPIO, 1);
                vTaskDelay(pdMS_TO_TICKS(1500));
                gpio_set_level(TEST_LOCK_GPIO, 0);
                printf("[LOCK] Chu ky %d/3: KHOA (nghi 2s)...\n", i);
                vTaskDelay(pdMS_TO_TICKS(2000));
            }
            printf("[LOCK] Hoan tat 3 chu ky. Neu ESP32 khong bi reset -> nguon 12V & diode D1 OK!\n");
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
