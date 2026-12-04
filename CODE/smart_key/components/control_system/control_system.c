#include "control_system.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "as608.h"
#include "dfplayer.h"
#include "keypad4x4.h"
#include "lcd1602.h"
#include "rc522.h"

extern int lenght_password;

static const char *TAG = "CONTROL_SYS";

/* ==================== CAU HINH & DU LIEU NVS ==================== */

#define DEFAULT_PASSWORD "1234"
#define PIN_MIN_LEN 4
#define PIN_MAX_LEN 8
#define MAX_RFID_CARDS 20U
#define UNLOCK_DURATION_MS 3000U
#define FEEDBACK_DURATION_MS 2000U
#define DFPLAYER_DEFAULT_VOL 18U

#define NVS_NAMESPACE "smart_key"
#define NVS_KEY_DATA "sys_cfg"
#define SYS_DATA_MAGIC 0x534B3034UL

typedef struct
{
    uint32_t magic;
    char password[PIN_MAX_LEN + 1];
    uint8_t rfid_uids[MAX_RFID_CARDS][4];
    uint8_t rfid_count;
} sys_data_t;

volatile system_state_t current_state = IDLE_STATE;
QueueHandle_t system_queue = NULL;
QueueHandle_t lcd_queue = NULL;
QueueHandle_t dfplayer_queue = NULL;

static SemaphoreHandle_t s_data_mutex = NULL;
static sys_data_t s_data;
static bool s_nvs_ok = false;

static bool s_lock_is_open = false;
static system_event_t s_evt;
static system_event_t s_pending_event = CHANGE_PASSWORD_EVENT;
static TickType_t s_unlock_deadline = 0;
static bool s_reset_lcd_pending = false;
static TickType_t s_reset_lcd_deadline = 0;
static int s_prev_pwd_len = 0;

static void storage_save_locked(void)
{
    if (!s_nvs_ok)
        return;
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return;
    if (nvs_set_blob(h, NVS_KEY_DATA, &s_data, sizeof(s_data)) == ESP_OK)
    {
        nvs_commit(h);
    }
    nvs_close(h);
}

static bool pin_is_valid_str(const char *pin)
{
    if (pin[PIN_MAX_LEN] != '\0')
        return false;
    size_t len = strlen(pin);
    return len >= PIN_MIN_LEN && len <= PIN_MAX_LEN;
}

static bool storage_init_and_load(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    s_nvs_ok = (err == ESP_OK);
    if (!s_nvs_ok)
        return false;

    bool loaded = false;
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK)
    {
        sys_data_t tmp;
        size_t sz = sizeof(tmp);
        if (nvs_get_blob(h, NVS_KEY_DATA, &tmp, &sz) == ESP_OK &&
            sz == sizeof(tmp) &&
            tmp.magic == SYS_DATA_MAGIC &&
            tmp.rfid_count <= MAX_RFID_CARDS &&
            pin_is_valid_str(tmp.password))
        {
            s_data = tmp;
            loaded = true;
        }
        nvs_close(h);
    }

    if (!loaded)
    {
        memset(&s_data, 0, sizeof(s_data));
        s_data.magic = SYS_DATA_MAGIC;
        strncpy(s_data.password, DEFAULT_PASSWORD, PIN_MAX_LEN);
        s_data.password[PIN_MAX_LEN] = '\0';
        storage_save_locked();
        ESP_LOGI(TAG, "Khoi tao NVS mac dinh (PIN=%s)", s_data.password);
    }
    else
    {
        ESP_LOGI(TAG, "Tai NVS OK (%u the RFID)", (unsigned)s_data.rfid_count);
    }
    return true;
}

/* ==================== CAC HAM CHUC NANG NVS & KHOA ==================== */

void control_system_lock_set(bool open)
{
    const int level = open ? LOCK_ACTIVE_LEVEL : (LOCK_ACTIVE_LEVEL ? 0 : 1);
    gpio_set_level(LOCK_CTRL_GPIO, level);
}

bool control_system_check_password(const char *pin)
{
    if (!pin || pin[0] == '\0')
        return false;
    bool ok = false;
    if (s_data_mutex)
        xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    ok = (strcmp(pin, s_data.password) == 0);
    if (s_data_mutex)
        xSemaphoreGive(s_data_mutex);
    return ok;
}

bool control_system_change_password(const char *pin)
{
    if (!pin)
        return false;
    size_t len = strlen(pin);
    if (len < PIN_MIN_LEN || len > PIN_MAX_LEN)
        return false;

    if (s_data_mutex)
        xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    strncpy(s_data.password, pin, PIN_MAX_LEN);
    s_data.password[PIN_MAX_LEN] = '\0';
    storage_save_locked();
    if (s_data_mutex)
        xSemaphoreGive(s_data_mutex);
    return true;
}

bool control_system_check_rfid(const uint8_t uid[4])
{
    if (!uid)
        return false;
    bool ok = false;
    if (s_data_mutex)
        xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    ok = rc522_uid_match(uid, s_data.rfid_uids, s_data.rfid_count);
    if (s_data_mutex)
        xSemaphoreGive(s_data_mutex);
    return ok;
}

int control_system_add_rfid(const uint8_t uid[4])
{
    if (!uid)
        return -1;
    int res = -2;
    if (s_data_mutex)
        xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    if (rc522_uid_match(uid, s_data.rfid_uids, s_data.rfid_count))
    {
        res = -1;
    }
    else if (s_data.rfid_count < MAX_RFID_CARDS)
    {
        memcpy(s_data.rfid_uids[s_data.rfid_count++], uid, 4);
        storage_save_locked();
        res = 0;
    }
    if (s_data_mutex)
        xSemaphoreGive(s_data_mutex);
    return res;
}

int control_system_delete_rfid(const uint8_t uid[4])
{
    if (!uid)
        return -1;
    int res = -1;
    if (s_data_mutex)
        xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    for (size_t i = 0; i < s_data.rfid_count; i++)
    {
        if (memcmp(s_data.rfid_uids[i], uid, 4) == 0)
        {
            size_t tail = (size_t)s_data.rfid_count - i - 1U;
            if (tail > 0)
            {
                memmove(&s_data.rfid_uids[i], &s_data.rfid_uids[i + 1U], tail * 4U);
            }
            s_data.rfid_count--;
            storage_save_locked();
            res = 0;
            break;
        }
    }
    if (s_data_mutex)
        xSemaphoreGive(s_data_mutex);
    return res;
}

/* ==================== CAC HAM ACTION CUA FSM ==================== */

static void fsm_dispatch(system_event_t evt);

static void send_lcd_event(system_event_t evt)
{
    if (lcd_queue)
        xQueueSend(lcd_queue, &evt, 0);
}

static void send_audio_event(system_event_t evt)
{
    if (dfplayer_queue)
        xQueueSend(dfplayer_queue, &evt, 0);
}

static void action_forward_lcd(void)
{
    s_reset_lcd_pending = false;
    send_lcd_event(s_evt);
}

static void action_notify_all(void)
{
    s_prev_pwd_len = 0;
    s_reset_lcd_pending = false;
    send_lcd_event(s_evt);
    send_audio_event(s_evt);
}

static void action_unlock(void)
{
    control_system_lock_set(true);
    s_lock_is_open = true;
    s_unlock_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(UNLOCK_DURATION_MS);
    s_reset_lcd_pending = false;
    send_lcd_event(s_evt);
    send_audio_event(s_evt);
}

static void action_feedback(void)
{
    s_reset_lcd_pending = true;
    s_reset_lcd_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(FEEDBACK_DURATION_MS);
    send_lcd_event(s_evt);
    send_audio_event(s_evt);
}

static void action_pwd_keypad(void)
{
    if (s_prev_pwd_len == 0 && lenght_password == 0)
    {
        current_state = VERIFY_STATE;
        send_lcd_event(IDLE_EVENT);
        return;
    }
    s_prev_pwd_len = lenght_password;
    send_lcd_event(KEYPAD_EVENT);
}

static void action_cancel(void)
{
    s_reset_lcd_pending = false;
    send_lcd_event(IDLE_EVENT);
}

static void action_begin_verify(void)
{
    s_pending_event = s_evt;
    s_prev_pwd_len = 0;
    s_reset_lcd_pending = false;
    send_lcd_event(KEYPAD_EVENT);
    send_audio_event(VERIFY_PASSWORD_EVENT);
}

static void action_verify_passed(void)
{
    fsm_dispatch(s_pending_event);
}

static const system_fsm_t s_fsm_table[] = {
    /* current_state          event                   action              next_state */
    {VERIFY_STATE, IDLE_EVENT, action_forward_lcd, VERIFY_STATE},
    {VERIFY_STATE, KEYPAD_EVENT, action_forward_lcd, VERIFY_STATE},
    {VERIFY_STATE, VERIFY_DONE_EVENT, action_unlock, VERIFY_STATE},
    {VERIFY_STATE, RFID_EVENT, action_unlock, VERIFY_STATE},
    {VERIFY_STATE, FINGERPRINT_EVENT, action_unlock, VERIFY_STATE},
    {VERIFY_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},

    {VERIFY_STATE, CHANGE_PASSWORD_EVENT, action_begin_verify, VERIFY_PASSWORD_STATE},
    {VERIFY_STATE, ADD_FINGERPRINT_EVENT, action_begin_verify, VERIFY_PASSWORD_STATE},
    {VERIFY_STATE, ADD_RFID_EVENT, action_begin_verify, VERIFY_PASSWORD_STATE},
    {VERIFY_STATE, DELETE_RFID_EVENT, action_begin_verify, VERIFY_PASSWORD_STATE},

    {VERIFY_PASSWORD_STATE, KEYPAD_EVENT, action_pwd_keypad, VERIFY_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE, VERIFY_DONE_EVENT, action_verify_passed, VERIFY_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},
    {VERIFY_PASSWORD_STATE, CHANGE_PASSWORD_EVENT, action_notify_all, CHANGE_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE, ADD_RFID_EVENT, action_notify_all, ADD_RFID_STATE},
    {VERIFY_PASSWORD_STATE, DELETE_RFID_EVENT, action_notify_all, DELETE_RFID_STATE},
    {VERIFY_PASSWORD_STATE, ADD_FINGERPRINT_EVENT, action_notify_all, ADD_FINGERPRINT_STATE},

    {CHANGE_PASSWORD_STATE, KEYPAD_EVENT, action_pwd_keypad, CHANGE_PASSWORD_STATE},
    {CHANGE_PASSWORD_STATE, CHANGE_PASSWORD_DONE_EVENT, action_feedback, VERIFY_STATE},
    {CHANGE_PASSWORD_STATE, DUPLICATE_EVENT, action_feedback, VERIFY_STATE},
    {CHANGE_PASSWORD_STATE, INVALID_PASSWORD_EVENT, action_feedback, VERIFY_STATE},
    {CHANGE_PASSWORD_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},

    {ADD_RFID_STATE, ADD_RFID_DONE_EVENT, action_feedback, VERIFY_STATE},
    {ADD_RFID_STATE, DUPLICATE_EVENT, action_feedback, VERIFY_STATE},
    {ADD_RFID_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},
    {ADD_RFID_STATE, KEYPAD_EVENT, action_cancel, VERIFY_STATE},

    {DELETE_RFID_STATE, DELETE_RFID_DONE_EVENT, action_feedback, VERIFY_STATE},
    {DELETE_RFID_STATE, CARD_NOT_FOUND_EVENT, action_feedback, VERIFY_STATE},
    {DELETE_RFID_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},
    {DELETE_RFID_STATE, KEYPAD_EVENT, action_cancel, VERIFY_STATE},

    {ADD_FINGERPRINT_STATE, FINGERPRINT_STEP2_EVENT, action_notify_all, ADD_FINGERPRINT_STATE},
    {ADD_FINGERPRINT_STATE, FINGERPRINT_DONE_EVENT, action_feedback, VERIFY_STATE},
    {ADD_FINGERPRINT_STATE, DUPLICATE_EVENT, action_feedback, VERIFY_STATE},
    {ADD_FINGERPRINT_STATE, VERIFY_FAIL_EVENT, action_feedback, VERIFY_STATE},
    {ADD_FINGERPRINT_STATE, KEYPAD_EVENT, action_cancel, VERIFY_STATE},
};

static void fsm_dispatch(system_event_t evt)
{
    s_evt = evt;
    const size_t n = sizeof(s_fsm_table) / sizeof(s_fsm_table[0]);
    const system_state_t cur = current_state;
    for (size_t i = 0; i < n; i++)
    {
        if (s_fsm_table[i].current_state == cur && s_fsm_table[i].event == evt)
        {
            current_state = s_fsm_table[i].next_state;
            if (s_fsm_table[i].action)
            {
                s_fsm_table[i].action();
            }
            return;
        }
    }
}

/* ==================== TASK FSM HE THONG ==================== */

static void fsm_task(void *arg)
{
    (void)arg;
    current_state = IDLE_STATE;
    lcd1602_show("IDLE STATE", "Doc NVS & KT...");

    /* 1. IDLE_STATE: Lay du lieu tu NVS va kiem tra ket noi cac ngoai vi */
    bool nvs_ok = storage_init_and_load();

    while (current_state == IDLE_STATE)
    {
        bool lcd_ok = lcd1602_is_ready();
        bool kp_ok = keypad4x4_is_ready();
        bool rfid_ok = rc522_check_connection();
        bool fp_ok = as608_check_connection();

        if (nvs_ok && lcd_ok && kp_ok && rfid_ok && fp_ok)
        {
            ESP_LOGI(TAG, "IDLE_STATE OK -> chuyen sang VERIFY_STATE va tao cac task");
            current_state = VERIFY_STATE;
            break;
        }

        char status_line[17];
        snprintf(status_line, sizeof(status_line), "L%d K%d R%d V%d #=BQ",
                 lcd_ok, kp_ok, rfid_ok, fp_ok);
        lcd1602_show("KT KET NOI...", status_line);
        ESP_LOGW(TAG, "Dang cho ket noi: NVS=%d LCD=%d KP=%d RFID=%d FP=%d",
                 nvs_ok, lcd_ok, kp_ok, rfid_ok, fp_ok);

        if (keypad4x4_get_key() == '#')
        {
            ESP_LOGW(TAG, "Bo qua kiem tra ket noi bang '#' -> VERIFY_STATE");
            current_state = VERIFY_STATE;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    /* 2. Vao VERIFY_STATE: Tao cac task thanh phan */
    xTaskCreate(keypad_task, "keypad_task", 4096, NULL, 5, NULL);
    xTaskCreate(lcd_task, "lcd_task", 4096, NULL, 4, NULL);
    xTaskCreate(fingerprint_task, "fingerprint_task", 4096, NULL, 5, NULL);
    xTaskCreate(rfid_task, "rfid_task", 4096, NULL, 5, NULL);
    xTaskCreate(dfplayer_task, "dfplayer_task", 3072, NULL, 4, NULL);
    send_lcd_event(IDLE_EVENT);
    send_audio_event(SYSTEM_READY_EVENT);

    /* 3. Vong lap dieu phoi su kien FSM */
    while (1)
    {
        if (xQueueReceive(system_queue, &s_evt, pdMS_TO_TICKS(100)) == pdTRUE)
        {
            fsm_dispatch(s_evt);
        }

        const TickType_t now = xTaskGetTickCount();

        if (s_lock_is_open && (int32_t)(now - s_unlock_deadline) >= 0)
        {
            s_lock_is_open = false;
            control_system_lock_set(false);
            send_audio_event(DOOR_LOCKED_EVENT);
            fsm_dispatch(IDLE_EVENT);
        }

        if (s_reset_lcd_pending && (int32_t)(now - s_reset_lcd_deadline) >= 0)
        {
            s_reset_lcd_pending = false;
            if (current_state == VERIFY_STATE)
            {
                fsm_dispatch(IDLE_EVENT);
            }
        }
    }
}

/* ==================== KHOI TAO & CHAY HE THONG ==================== */

esp_err_t control_system_init(void)
{
    const gpio_config_t lock_cfg = {
        .pin_bit_mask = (1ULL << LOCK_CTRL_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&lock_cfg);
    if (err != ESP_OK)
        return err;
    control_system_lock_set(false);

    if (!s_data_mutex)
        s_data_mutex = xSemaphoreCreateMutex();
    if (!system_queue)
        system_queue = xQueueCreate(16, sizeof(system_event_t));
    if (!lcd_queue)
        lcd_queue = xQueueCreate(8, sizeof(system_event_t));
    if (!dfplayer_queue)
        dfplayer_queue = xQueueCreate(8, sizeof(system_event_t));

    if (!s_data_mutex || !system_queue || !lcd_queue || !dfplayer_queue)
    {
        ESP_LOGE(TAG, "Khong du bo nho tao queue/mutex");
        return ESP_ERR_NO_MEM;
    }

    lcd1602_init(LCD_SDA_GPIO, LCD_SCL_GPIO, LCD_I2C_ADDR);
    keypad4x4_init();
    rc522_init(RFID_CS_GPIO, RFID_MOSI_GPIO, RFID_SCK_GPIO, RFID_MISO_GPIO, RFID_RST_GPIO);
    as608_init(AS608_RX_GPIO, AS608_TX_GPIO);
    if (dfplayer_init(DFPLAYER_RX_GPIO, DFPLAYER_TX_GPIO) == ESP_OK)
    {
        dfplayer_set_volume(DFPLAYER_DEFAULT_VOL);
    }

    return ESP_OK;
}

void control_system_run(void)
{
    xTaskCreate(fsm_task, "fsm_task", 4096, NULL, 6, NULL);
}
