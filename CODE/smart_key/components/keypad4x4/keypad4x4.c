#include "keypad4x4.h"
#include <stdbool.h>
#include <string.h>
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "control_system.h"
#include "ble_prov.h"

#define max_length_password 8
#define LONG_PRESS_MS       3000

static const char *TAG = "KEYPAD4X4";
static bool s_ready = false;
char enter_password[max_length_password + 1] = "";
int lenght_password = 0;

static const gpio_num_t keypad_rows[4] = {
    KEYPAD_ROW1_GPIO, KEYPAD_ROW2_GPIO, KEYPAD_ROW3_GPIO, KEYPAD_ROW4_GPIO};
static const gpio_num_t keypad_cols[4] = {
    KEYPAD_COL1_GPIO, KEYPAD_COL2_GPIO, KEYPAD_COL3_GPIO, KEYPAD_COL4_GPIO};

static const char keymap[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}};

/* ==================== TANG GIAO TIEP QUET MA TRAN GPIO ==================== */

static char scan_matrix(void)
{
    for (int r = 0; r < 4; r++)
    {
        gpio_set_level(keypad_rows[r], 0);
        esp_rom_delay_us(200);
        for (int c = 0; c < 4; c++)
        {
            if (gpio_get_level(keypad_cols[c]) == 0)
            {
                gpio_set_level(keypad_rows[r], 1);
                return keymap[r][c];
            }
        }
        gpio_set_level(keypad_rows[r], 1);
    }
    return '\0';
}

/* ==================== TANG HAM CHUC NANG HE THONG ==================== */

esp_err_t keypad4x4_init(void)
{
    s_ready = false;

    gpio_config_t row_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < 4; i++)
    {
        row_cfg.pin_bit_mask |= (1ULL << keypad_rows[i]);
    }
    esp_err_t err = gpio_config(&row_cfg);
    if (err != ESP_OK)
        return err;

    gpio_config_t col_cfg = {
        .pin_bit_mask = 0,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < 4; i++)
    {
        col_cfg.pin_bit_mask |= (1ULL << keypad_cols[i]);
    }
    err = gpio_config(&col_cfg);
    if (err != ESP_OK)
        return err;

    for (int i = 0; i < 4; i++)
    {
        gpio_set_level(keypad_rows[i], 1);
    }

    s_ready = true;
    ESP_LOGI(TAG, "Keypad 4x4 initialized");
    return ESP_OK;
}

bool keypad4x4_is_ready(void)
{
    return s_ready;
}

char keypad4x4_get_key(void)
{
    if (!s_ready)
        return '\0';

    static bool key_latched = false;
    static int release_cnt = 0;
    char key = scan_matrix();

    if (key == '\0')
    {
        if (++release_cnt >= 2)
        {
            key_latched = false;
        }
        return '\0';
    }
    release_cnt = 0;
    if (key_latched)
    {
        return '\0';
    }

    esp_rom_delay_us(15000);
    if (scan_matrix() != key)
    {
        return '\0';
    }

    key_latched = true;
    return key;
}

bool keypad4x4_is_pressed(char key)
{
    return s_ready && scan_matrix() == key;
}

static bool pop_password(void)
{
    if (lenght_password == 0)
        return false;
    enter_password[--lenght_password] = '\0';
    return true;
}

static void clear_enter_password(void)
{
    enter_password[0] = '\0';
    lenght_password = 0;
}

static bool is_held_for(char target, int hold_ms)
{
    int held_ms = 0;
    while (keypad4x4_is_pressed(target) && held_ms < hold_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(20));
        held_ms += 20;
    }
    return held_ms >= hold_ms;
}

static void wait_key_release(char target)
{
    while (keypad4x4_is_pressed(target))
    {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void keypad_task(void *arg)
{
    (void)arg;
    system_event_t evt;
    char key;
    while (1)
    {
        key = keypad4x4_get_key();
        if (key == '\0')
        {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (control_system_is_locked_out())
        {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        /* Giu phim #, * hoac 0 trong 3 giay (o man hinh cho, chua go PIN) */
        if (current_state == VERIFY_STATE && lenght_password == 0)
        {
            if (key == '#' && is_held_for('#', LONG_PRESS_MS))
            {
                ESP_LOGI(TAG, "Giu # %d ms -> bat BLE", LONG_PRESS_MS);
                ble_prov_enable();
                wait_key_release('#');
                continue;
            }
            if (key == '*' && is_held_for('*', LONG_PRESS_MS))
            {
                ESP_LOGI(TAG, "Giu * %d ms -> kiem tra Wi-Fi", LONG_PRESS_MS);
                evt = WIFI_STATUS_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
                wait_key_release('*');
                continue;
            }
            if (key == '0' && is_held_for('0', LONG_PRESS_MS))
            {
                ESP_LOGW(TAG, "Giu 0 %d ms -> reset ESP32", LONG_PRESS_MS);
                evt = SYSTEM_RESET_EVENT;
                if (lcd_queue) xQueueSend(lcd_queue, &evt, 0);
                vTaskDelay(pdMS_TO_TICKS(500));
                esp_restart();
            }
        }

        if (current_state == VERIFY_STATE)
        {
            if (key == 'A')
            {
                clear_enter_password();
                evt = CHANGE_PASSWORD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == 'B')
            {
                clear_enter_password();
                evt = ADD_RFID_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == 'C')
            {
                clear_enter_password();
                evt = DELETE_RFID_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == 'D')
            {
                clear_enter_password();
                evt = ADD_FINGERPRINT_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == '*')
            {
                if (pop_password())
                {
                    evt = KEYPAD_EVENT;
                    xQueueSend(system_queue, &evt, portMAX_DELAY);
                }
            }
            else if (key == '#')
            {
                if (lenght_password > 0)
                {
                    bool ok = control_system_check_password(enter_password);
                    clear_enter_password();
                    evt = ok ? VERIFY_DONE_EVENT : VERIFY_FAIL_EVENT;
                    xQueueSend(system_queue, &evt, portMAX_DELAY);
                }
            }
            else if (key >= '0' && key <= '9' && lenght_password < max_length_password)
            {
                enter_password[lenght_password++] = key;
                enter_password[lenght_password] = '\0';
                evt = KEYPAD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
        }
        else if (current_state == VERIFY_PASSWORD_STATE)
        {
            if (key == '*')
            {
                pop_password();
                evt = KEYPAD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == '#')
            {
                if (lenght_password > 0)
                {
                    bool ok = control_system_check_password(enter_password);
                    clear_enter_password();
                    evt = ok ? VERIFY_DONE_EVENT : VERIFY_FAIL_EVENT;
                    xQueueSend(system_queue, &evt, portMAX_DELAY);
                }
            }
            else if (key >= '0' && key <= '9' && lenght_password < max_length_password)
            {
                enter_password[lenght_password++] = key;
                enter_password[lenght_password] = '\0';
                evt = KEYPAD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
        }
        else if (current_state == CHANGE_PASSWORD_STATE)
        {
            if (key == '*')
            {
                pop_password();
                evt = KEYPAD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
            else if (key == '#')
            {
                if (lenght_password > 0)
                {
                    if (control_system_check_password(enter_password))
                    {
                        evt = DUPLICATE_EVENT;
                    }
                    else if (control_system_change_password(enter_password))
                    {
                        evt = CHANGE_PASSWORD_DONE_EVENT;
                    }
                    else
                    {
                        evt = INVALID_PASSWORD_EVENT;
                    }
                    clear_enter_password();
                    xQueueSend(system_queue, &evt, portMAX_DELAY);
                }
            }
            else if (key >= '0' && key <= '9' && lenght_password < max_length_password)
            {
                enter_password[lenght_password++] = key;
                enter_password[lenght_password] = '\0';
                evt = KEYPAD_EVENT;
                xQueueSend(system_queue, &evt, portMAX_DELAY);
            }
        }
        else if (key == '*')
        {
            clear_enter_password();
            evt = KEYPAD_EVENT;
            xQueueSend(system_queue, &evt, portMAX_DELAY);
        }
    }
}