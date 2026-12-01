#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "app_state.h"
#include "as608.h"
#include "board_pins.h"
#include "cloud_firebase.h"
#include "dfplayer.h"
#include "keypad4x4.h"
#include "lcd1602.h"
#include "rc522.h"
#include "web_server.h"

static const char *TAG = "SMART_KEY";

#define PIN_MAX_LENGTH      8
#define LOCKOUT_TIME_MS     30000
#define FEEDBACK_TIME_MS    2500

static char   s_entered_pin[PIN_MAX_LENGTH + 1];
static size_t s_entered_pin_len = 0;

static bool    s_feedback_active = false;
static int64_t s_feedback_until  = 0;

static bool    s_prev_uid_valid  = false;
static uint8_t s_prev_uid[4];
static int     s_rfid_miss_count = 0;
static bool    s_prev_fp_present = false;

static void lock_gpio_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << LOCK_CTRL_GPIO),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    gpio_set_level(LOCK_CTRL_GPIO, LOCK_ACTIVE_LEVEL ? 0 : 1);
}

void smart_door_play_audio(uint16_t track)
{
    bool enabled = false;
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    enabled = g_state.config.audio_enabled;
    xSemaphoreGiveRecursive(g_state.mutex);

    if (enabled && dfplayer_is_ready()) {
        dfplayer_play_track(track);
    }
}

void smart_door_update_lcd(const char *line1, const char *line2)
{
    if (!line1) line1 = "";
    if (!line2) line2 = "";

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    snprintf(g_state.lcd1, sizeof(g_state.lcd1), "%-16.16s", line1);
    snprintf(g_state.lcd2, sizeof(g_state.lcd2), "%-16.16s", line2);
    xSemaphoreGiveRecursive(g_state.mutex);

    lcd1602_show(g_state.lcd1, g_state.lcd2);
    web_broadcast_lcd(g_state.lcd1, g_state.lcd2);
}

void smart_door_flash_lcd(const char *line1, const char *line2, uint32_t duration_ms)
{
    smart_door_update_lcd(line1, line2);
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    s_feedback_active = true;
    s_feedback_until  = app_now_ms() + (int64_t)duration_ms;
    xSemaphoreGiveRecursive(g_state.mutex);
}

void smart_door_set_lock(bool unlock, bool play_lock_sound)
{
    int dur_sec = 3;
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    dur_sec = g_state.config.unlock_duration_sec;
    if (dur_sec < 1) dur_sec = 1;
    if (dur_sec > 10) dur_sec = 10; /* An toàn cuộn dây khóa chốt LY-03 12VDC */

    g_state.door_unlocked = unlock;
    if (unlock) {
        g_state.unlock_until_ms = app_now_ms() + (int64_t)dur_sec * 1000LL;
        gpio_set_level(LOCK_CTRL_GPIO, LOCK_ACTIVE_LEVEL ? 1 : 0);
        ESP_LOGI(TAG, "LY-03 Lock UNLOCKED on GPIO%d for %ds", LOCK_CTRL_GPIO, dur_sec);
    } else {
        g_state.unlock_until_ms = 0;
        gpio_set_level(LOCK_CTRL_GPIO, LOCK_ACTIVE_LEVEL ? 0 : 1);
        ESP_LOGI(TAG, "LY-03 Lock LOCKED on GPIO%d", LOCK_CTRL_GPIO);
    }
    xSemaphoreGiveRecursive(g_state.mutex);

    if (!unlock && play_lock_sound) {
        smart_door_play_audio(TRACK_DOOR_LOCKED);
    }
}

static void show_idle_screen(void)
{
    smart_door_update_lcd(" SMART DOOR S3  ", "TRANG THAI: KHOA");
}

void smart_door_record_access(const char *method, const char *user, bool valid,
                              const char *lcd1, const char *lcd2)
{
    char time_buf[24];
    app_format_time(time_buf, sizeof(time_buf));

    bool trigger_lockout = false;

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    /* Dịch mảng log lên đầu (mới nhất ở index 0) */
    if (g_state.log_count < MAX_LOG_ENTRIES) {
        g_state.log_count++;
    }
    if (g_state.log_count > 1) {
        memmove(&g_state.logs[1], &g_state.logs[0], (g_state.log_count - 1) * sizeof(log_entry_t));
    }
    strncpy(g_state.logs[0].time, time_buf, sizeof(g_state.logs[0].time) - 1);
    g_state.logs[0].time[sizeof(g_state.logs[0].time) - 1] = '\0';
    strncpy(g_state.logs[0].method, method, sizeof(g_state.logs[0].method) - 1);
    g_state.logs[0].method[sizeof(g_state.logs[0].method) - 1] = '\0';
    strncpy(g_state.logs[0].user, user, sizeof(g_state.logs[0].user) - 1);
    g_state.logs[0].user[sizeof(g_state.logs[0].user) - 1] = '\0';
    g_state.logs[0].valid = valid;
    storage_save_logs();

    if (valid) {
        g_state.wrong_attempts = 0;
    } else {
        g_state.wrong_attempts++;
        if (g_state.wrong_attempts >= g_state.config.max_wrong_attempts) {
            g_state.wrong_attempts = 0;
            g_state.lockout_until_ms = app_now_ms() + LOCKOUT_TIME_MS;
            trigger_lockout = true;
        }
    }
    xSemaphoreGiveRecursive(g_state.mutex);

    if (valid) {
        smart_door_set_lock(true, false);
        smart_door_update_lcd(lcd1, lcd2);
        smart_door_play_audio(TRACK_UNLOCK_OK);
    } else if (trigger_lockout) {
        smart_door_update_lcd("TAM KHOA 30 GIAY", "NHAP SAI QUA HAN");
        smart_door_play_audio(TRACK_LOCKOUT_ALARM);
    } else {
        smart_door_update_lcd(lcd1, lcd2);
        smart_door_play_audio(TRACK_ACCESS_DENIED);
    }

    char lcd1_snap[20], lcd2_snap[20];
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    s_feedback_active = true;
    s_feedback_until  = app_now_ms() + FEEDBACK_TIME_MS;
    strncpy(lcd1_snap, g_state.lcd1, sizeof(lcd1_snap) - 1);
    lcd1_snap[sizeof(lcd1_snap) - 1] = '\0';
    strncpy(lcd2_snap, g_state.lcd2, sizeof(lcd2_snap) - 1);
    lcd2_snap[sizeof(lcd2_snap) - 1] = '\0';
    xSemaphoreGiveRecursive(g_state.mutex);

    web_broadcast_access_event(method, user, valid, lcd1_snap, lcd2_snap, time_buf);
    web_broadcast_full_state();
}

void smart_door_verify_access(const char *method, const char *user, bool valid,
                              const char *lcd1, const char *lcd2)
{
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    const int mode = g_state.config.security_mode;
    const int dual_timeout = g_state.config.dual_timeout_sec;
    const bool dual_active = g_state.dual_active;
    char first_method[16];
    char first_user[48];
    strncpy(first_method, g_state.dual_first_method, sizeof(first_method));
    strncpy(first_user, g_state.dual_user, sizeof(first_user));
    xSemaphoreGiveRecursive(g_state.mutex);

    if (!valid) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_record_access(method, user, false, lcd1, lcd2);
        return;
    }

    if (mode == SEC_MODE_SINGLE || strcmp(method, "WEB") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_record_access(method, user, true, lcd1, lcd2);
        return;
    }

    /* Chế độ bảo mật 2 lớp (2FA) */
    if (!dual_active) {
        bool step1_ok = false;
        const char *prompt = "";
        if (mode == SEC_MODE_DUAL_FP_PIN && strcmp(method, "FINGERPRINT") == 0) {
            step1_ok = true;
            prompt = "NHAP MA PIN + #";
        } else if (mode == SEC_MODE_DUAL_RFID_PIN && strcmp(method, "RFID") == 0) {
            step1_ok = true;
            prompt = "NHAP MA PIN + #";
        } else if (mode == SEC_MODE_DUAL_FP_RFID &&
                   (strcmp(method, "FINGERPRINT") == 0 || strcmp(method, "RFID") == 0)) {
            step1_ok = true;
            prompt = (strcmp(method, "FINGERPRINT") == 0) ? "QUET THE RFID" : "DAT VAN TAY";
        }

        if (step1_ok) {
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            g_state.dual_active = true;
            strncpy(g_state.dual_first_method, method, sizeof(g_state.dual_first_method) - 1);
            strncpy(g_state.dual_user, user, sizeof(g_state.dual_user) - 1);
            strncpy(g_state.dual_prompt, prompt, sizeof(g_state.dual_prompt) - 1);
            g_state.dual_until_ms = app_now_ms() + (int64_t)dual_timeout * 1000LL;
            xSemaphoreGiveRecursive(g_state.mutex);

            smart_door_update_lcd("LOP 1 THANH CONG", prompt);
            smart_door_play_audio(TRACK_2FA_STEP1_OK);
            web_broadcast_full_state();
        } else {
            const char *need = (mode == SEC_MODE_DUAL_FP_PIN) ? "VAN TAY TRUOC" : "THE RFID TRUOC";
            smart_door_update_lcd("SAI THU TU 2FA!", need);
            smart_door_play_audio(TRACK_ACCESS_DENIED);
            s_feedback_active = true;
            s_feedback_until  = app_now_ms() + FEEDBACK_TIME_MS;
        }
    } else {
        bool step2_ok = false;
        if (mode == SEC_MODE_DUAL_FP_PIN &&
            strcmp(first_method, "FINGERPRINT") == 0 && strcmp(method, "KEYPAD") == 0) {
            step2_ok = true;
        } else if (mode == SEC_MODE_DUAL_RFID_PIN &&
                   strcmp(first_method, "RFID") == 0 && strcmp(method, "KEYPAD") == 0) {
            step2_ok = true;
        } else if (mode == SEC_MODE_DUAL_FP_RFID &&
                   ((strcmp(first_method, "FINGERPRINT") == 0 && strcmp(method, "RFID") == 0) ||
                    (strcmp(first_method, "RFID") == 0 && strcmp(method, "FINGERPRINT") == 0))) {
            step2_ok = true;
        }

        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        xSemaphoreGiveRecursive(g_state.mutex);

        if (step2_ok) {
            char combined[64];
            snprintf(combined, sizeof(combined), "%.42s + %s", first_user, method);
            smart_door_record_access("2FA", combined, true, "XAC THUC 2FA OK", "CHOT LY-03 MO");
        } else {
            smart_door_record_access(method, "Buoc 2 khong khop", false, "LOI BUOC 2 2FA", "PHIEN BI HUY");
        }
    }
}

/* ===================== Xử lý bàn phím 4x4 ===================== */
static void handle_keypad_char(char key)
{
    if (key == '*') {
        s_entered_pin_len = 0;
        s_entered_pin[0] = '\0';
        smart_door_update_lcd("NHAP MA PIN:", "DA XOA");
        s_feedback_active = true;
        s_feedback_until  = app_now_ms() + 1500;
        return;
    }

    if (key == 'C') {
        s_entered_pin_len = 0;
        s_entered_pin[0] = '\0';
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        g_state.rfid_learn_mode = false;
        g_state.rfid_learn_until_ms = 0;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_set_lock(false, true);
        show_idle_screen();
        web_broadcast_full_state();
        return;
    }

    if (key == '#' || key == 'D') {
        if (s_entered_pin_len == 0) return;

        char expected_pin[12];
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        strncpy(expected_pin, g_state.config.pin_code, sizeof(expected_pin));
        xSemaphoreGiveRecursive(g_state.mutex);

        const bool ok = (strcmp(s_entered_pin, expected_pin) == 0);
        s_entered_pin_len = 0;
        s_entered_pin[0] = '\0';

        if (ok) {
            smart_door_verify_access("KEYPAD", "Ma PIN Keypad 4x4", true, "MA PIN DUNG!", "CHOT LY-03 MO");
        } else {
            smart_door_verify_access("KEYPAD", "Nhap sai ma PIN", false, "MA PIN SAI!", "VUI LONG THU LAI");
        }
        return;
    }

    if (key == 'A') {
        smart_door_update_lcd("DAT NGON TAY", "LEN CAM BIEN...");
        s_feedback_active = true;
        s_feedback_until  = app_now_ms() + 3000;
        return;
    }

    if (key == 'B') {
        /* Phím B: Xem nhanh chế độ Wi-Fi & địa chỉ IP Web App trên LCD */
        char mode_str[16], ip_str[20];
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        strncpy(mode_str, g_state.wifi_mode_str, sizeof(mode_str) - 1);
        mode_str[sizeof(mode_str) - 1] = '\0';
        strncpy(ip_str, g_state.ip_str, sizeof(ip_str) - 1);
        ip_str[sizeof(ip_str) - 1] = '\0';
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_update_lcd(mode_str, ip_str);
        s_feedback_active = true;
        s_feedback_until  = app_now_ms() + 4000;
        return;
    }

    if (key >= '0' && key <= '9' && s_entered_pin_len < PIN_MAX_LENGTH) {
        s_entered_pin[s_entered_pin_len++] = key;
        s_entered_pin[s_entered_pin_len] = '\0';
        char masked[17] = "PIN: ";
        memset(masked + 5, '*', s_entered_pin_len);
        masked[5 + s_entered_pin_len] = '\0';
        smart_door_update_lcd(masked, "#=OK  *=XOA");
    }
}

/* ===================== Xử lý RFID RC522 ===================== */
static void poll_rfid(void)
{
    if (!rc522_is_ready()) return;

    uint8_t uid[4];
    if (!rc522_read_uid(uid)) {
        if (s_prev_uid_valid && ++s_rfid_miss_count >= 2) {
            s_prev_uid_valid = false;
            s_rfid_miss_count = 0;
        }
        return;
    }
    s_rfid_miss_count = 0;

    bool learning = false;
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    learning = g_state.rfid_learn_mode;
    xSemaphoreGiveRecursive(g_state.mutex);

    if (!learning && s_prev_uid_valid && memcmp(uid, s_prev_uid, sizeof(uid)) == 0) {
        return;
    }
    memcpy(s_prev_uid, uid, sizeof(uid));
    s_prev_uid_valid = true;

    char uid_str[16];
    snprintf(uid_str, sizeof(uid_str), "%02X:%02X:%02X:%02X", uid[0], uid[1], uid[2], uid[3]);
    ESP_LOGI(TAG, "RFID scanned UID: %s", uid_str);

    if (learning) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.rfid_learn_mode = false;
        g_state.rfid_learn_until_ms = 0;
        /* Chặn quét mở khóa 3.5s để thẻ vừa đưa ra/vào không bị hiểu nhầm là mở cửa */
        g_state.suppress_auth_until_ms = app_now_ms() + 3500LL;
        xSemaphoreGiveRecursive(g_state.mutex);

        smart_door_update_lcd("DA DOC UID THE", uid_str);
        web_broadcast_rfid_learned(uid_str);
        web_broadcast_full_state();
        s_feedback_active = true;
        s_feedback_until  = app_now_ms() + FEEDBACK_TIME_MS;
        return;
    }

    bool matched = false;
    char card_name[40] = "";
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    for (size_t i = 0; i < g_state.rfid_count; i++) {
        if (strcmp(g_state.rfid_list[i].uid, uid_str) == 0) {
            matched = true;
            strncpy(card_name, g_state.rfid_list[i].name, sizeof(card_name) - 1);
            break;
        }
    }
    xSemaphoreGiveRecursive(g_state.mutex);

    char detail[64];
    if (matched) {
        snprintf(detail, sizeof(detail), "%.36s (%s)", card_name, uid_str);
        smart_door_verify_access("RFID", detail, true, "THE RFID HOP LE", card_name);
    } else {
        snprintf(detail, sizeof(detail), "The la (%s)", uid_str);
        smart_door_verify_access("RFID", detail, false, "THE KHONG HOP LE", uid_str);
    }
}

/* ===================== Xử lý Vân tay AS608 ===================== */
static void enroll_progress_cb(const char *msg, bool done, bool ok, void *ctx)
{
    (void)ctx;
    web_broadcast_fp_enroll_status(msg, done, ok);
    smart_door_update_lcd(ok ? "DANG KY OK!" : "DANG KY VAN TAY", msg);
}

static void handle_pending_fp_enroll(void)
{
    uint16_t id = 0;
    char name[40] = "";
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    if (!g_state.fp_enroll_pending) {
        xSemaphoreGiveRecursive(g_state.mutex);
        return;
    }
    g_state.fp_enroll_pending = false;
    g_state.fp_enroll_active = true;
    id = g_state.fp_enroll_id;
    strncpy(name, g_state.fp_enroll_name, sizeof(name) - 1);
    xSemaphoreGiveRecursive(g_state.mutex);

    /* An toàn cuộn dây LY-03: đảm bảo ngắt khóa trước khi vào bước enroll kéo dài */
    if (g_state.door_unlocked) {
        smart_door_set_lock(false, false);
    }

    web_broadcast_full_state();
    bool ok = as608_enroll(id, enroll_progress_cb, NULL);

    /* Luôn đặt cờ chờ nhấc tay + chặn mở khóa 3s sau khi kết thúc enroll (kể cả khi lỗi/hết giờ) */
    s_prev_fp_present = true;
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    g_state.fp_enroll_active = false;
    g_state.suppress_auth_until_ms = app_now_ms() + 3000LL;
    if (ok) {
        g_state.hw.as608 = as608_is_ready();
        bool updated = false;
        for (size_t i = 0; i < g_state.fp_count; i++) {
            if (g_state.fp_list[i].id == id) {
                strncpy(g_state.fp_list[i].name, name, sizeof(g_state.fp_list[i].name) - 1);
                app_format_time(g_state.fp_list[i].added_at, sizeof(g_state.fp_list[i].added_at));
                updated = true;
                break;
            }
        }
        if (!updated && g_state.fp_count < MAX_FP_USERS) {
            fp_entry_t *e = &g_state.fp_list[g_state.fp_count++];
            e->id = id;
            strncpy(e->name, name, sizeof(e->name) - 1);
            e->name[sizeof(e->name) - 1] = '\0';
            app_format_time(e->added_at, sizeof(e->added_at));
        }
        storage_save_fp();
    }
    xSemaphoreGiveRecursive(g_state.mutex);

    if (ok) {
        smart_door_play_audio(TRACK_ENROLL_OK);
    }
    web_broadcast_full_state();

    s_feedback_active = true;
    s_feedback_until  = app_now_ms() + FEEDBACK_TIME_MS;
}

static void poll_fingerprint(void)
{
    uint16_t fid = 0;
    bool present = false;
    bool matched = as608_poll_identify(&fid, &present);

    if (!g_state.hw.as608 && as608_is_ready()) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.hw.as608 = true;
        xSemaphoreGiveRecursive(g_state.mutex);
        web_broadcast_full_state();
    }

    if (!present) {
        s_prev_fp_present = false;
        return;
    }
    if (s_prev_fp_present) {
        return; /* Chờ nhấc ngón tay trước khi quét lượt tiếp theo */
    }
    s_prev_fp_present = true;

    if (!matched) {
        smart_door_verify_access("FINGERPRINT", "Van tay khong khop", false, "VAN TAY SAI!", "TU CHOI MO KHOA");
        return;
    }

    /* Kiểm tra tên chủ vân tay trong danh sách NVS (nếu có) */
    char user_label[64];
    char short_name[20];
    snprintf(user_label, sizeof(user_label), "ID #%u", (unsigned)fid);
    snprintf(short_name, sizeof(short_name), "ID #%u OK", (unsigned)fid);

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    for (size_t i = 0; i < g_state.fp_count; i++) {
        if (g_state.fp_list[i].id == fid) {
            snprintf(user_label, sizeof(user_label), "%.36s (ID #%u)", g_state.fp_list[i].name, (unsigned)fid);
            snprintf(short_name, sizeof(short_name), "%.16s", g_state.fp_list[i].name);
            break;
        }
    }
    xSemaphoreGiveRecursive(g_state.mutex);

    smart_door_verify_access("FINGERPRINT", user_label, true, "VAN TAY HOP LE", short_name);
}

/* ===================== ENTRY POINT ===================== */
void app_main(void)
{
    ESP_LOGI(TAG, "=== SmartDoor S3 (ESP32-S3-WROOM-1, PCB Smart_key) ===");

    storage_init();
    storage_load_all();
    lock_gpio_init();

    const gpio_num_t kp_rows[4] = {
        KEYPAD_ROW1_GPIO, KEYPAD_ROW2_GPIO, KEYPAD_ROW3_GPIO, KEYPAD_ROW4_GPIO
    };
    const gpio_num_t kp_cols[4] = {
        KEYPAD_COL1_GPIO, KEYPAD_COL2_GPIO, KEYPAD_COL3_GPIO, KEYPAD_COL4_GPIO
    };

    g_state.hw.lcd      = (lcd1602_init(LCD_SDA_GPIO, LCD_SCL_GPIO, LCD_I2C_ADDR) == ESP_OK);
    lcd1602_show(" SMART DOOR S3  ", "DANG KHOI DONG..");

    g_state.hw.keypad   = (keypad4x4_init(kp_rows, kp_cols) == ESP_OK);
    g_state.hw.rc522    = (rc522_init(RFID_CS_GPIO, RFID_MOSI_GPIO, RFID_SCK_GPIO,
                                      RFID_MISO_GPIO, RFID_RST_GPIO) == ESP_OK);
    g_state.hw.as608    = (as608_init(AS608_RX_GPIO, AS608_TX_GPIO) == ESP_OK);
    g_state.hw.dfplayer = (dfplayer_init(DFPLAYER_RX_GPIO, DFPLAYER_TX_GPIO) == ESP_OK);

    if (g_state.hw.dfplayer) {
        dfplayer_set_volume((uint8_t)g_state.config.audio_volume);
    }

    ESP_LOGI(TAG, "HW Health: LCD=%s | Keypad=%s | RC522=%s | AS608=%s | DFPlayer=%s",
             g_state.hw.lcd ? "OK" : "FAIL",
             g_state.hw.keypad ? "OK" : "FAIL",
             g_state.hw.rc522 ? "OK" : "FAIL",
             g_state.hw.as608 ? "OK" : "FAIL",
             g_state.hw.dfplayer ? "OK" : "FAIL");

    wifi_and_webserver_start();
    cloud_firebase_start();

    smart_door_update_lcd(g_state.wifi_mode_str, g_state.ip_str);
    smart_door_play_audio(TRACK_SYSTEM_READY);
    vTaskDelay(pdMS_TO_TICKS(1800));
    show_idle_screen();

    int64_t last_rfid_ms = 0;
    int64_t last_fp_ms   = 0;
    int last_lockout_sec = -1;

    while (true) {
        const int64_t now = app_now_ms();

        /* 1. Đổi Wi-Fi nếu Web yêu cầu */
        bool need_wifi = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        need_wifi = g_state.wifi_reconnect_pending;
        g_state.wifi_reconnect_pending = false;
        xSemaphoreGiveRecursive(g_state.mutex);
        if (need_wifi) {
            /* An toàn cuộn dây LY-03: ngắt chốt trước khi chờ kết nối Wi-Fi (tối đa 8s) */
            if (g_state.door_unlocked) {
                smart_door_set_lock(false, false);
            }
            smart_door_update_lcd("KET NOI WI-FI...", g_state.config.wifi_ssid);
            wifi_apply_new_credentials();
            smart_door_flash_lcd(g_state.wifi_mode_str, g_state.ip_str, 2500);
        }

        /* 2. Tự động nhả chốt khóa LY-03 12VDC khi hết thời gian giữ mở */
        bool auto_relock = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        if (g_state.door_unlocked && now >= g_state.unlock_until_ms) {
            auto_relock = true;
        }
        xSemaphoreGiveRecursive(g_state.mutex);
        if (auto_relock) {
            smart_door_set_lock(false, true);
            show_idle_screen();
            web_broadcast_full_state();
        }

        /* 3. Hết thời gian chờ bước 2 của 2FA */
        bool dual_expired = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        if (g_state.dual_active && now >= g_state.dual_until_ms) {
            g_state.dual_active = false;
            dual_expired = true;
        }
        xSemaphoreGiveRecursive(g_state.mutex);
        if (dual_expired) {
            smart_door_update_lcd("HET GIO 2FA!", "PHIEN BI HUY");
            smart_door_play_audio(TRACK_2FA_TIMEOUT);
            s_feedback_active = true;
            s_feedback_until  = now + FEEDBACK_TIME_MS;
            web_broadcast_full_state();
        }

        /* 4. Hết thời gian chờ học thẻ RFID (30s) */
        bool learn_expired = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        if (g_state.rfid_learn_mode && g_state.rfid_learn_until_ms > 0 && now >= g_state.rfid_learn_until_ms) {
            g_state.rfid_learn_mode = false;
            g_state.rfid_learn_until_ms = 0;
            learn_expired = true;
        }
        xSemaphoreGiveRecursive(g_state.mutex);
        if (learn_expired) {
            smart_door_update_lcd("HET GIO HOC THE", "QUAY LAI CHO...");
            web_broadcast_full_state();
            s_feedback_active = true;
            s_feedback_until  = now + 2000;
        }

        /* 5. Trả LCD về màn hình chờ khi hết thời gian hiển thị thông báo */
        bool restore_idle = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        if (s_feedback_active && now >= s_feedback_until && !g_state.door_unlocked) {
            s_feedback_active = false;
            if (g_state.lockout_until_ms <= now && !g_state.rfid_learn_mode && !g_state.fp_enroll_pending) {
                restore_idle = true;
            }
        }
        xSemaphoreGiveRecursive(g_state.mutex);
        if (restore_idle) {
            show_idle_screen();
        }

        /* 6. Xử lý đăng ký vân tay từ Web (chặn toàn bộ nhận diện mở cửa trong lúc đăng ký) */
        handle_pending_fp_enroll();

        /* 7. Nếu đang ở chế độ HỌC THẺ RFID: chỉ đọc thẻ học UID (hoặc nhấn 'C' để hủy),
         *    TUYỆT ĐỐI KHÔNG chạy mở cửa bằng vân tay hay mã PIN */
        bool in_rfid_learn = false;
        bool suppress_auth = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        in_rfid_learn = g_state.rfid_learn_mode;
        suppress_auth = g_state.fp_enroll_pending || g_state.fp_enroll_active ||
                        (now < g_state.suppress_auth_until_ms);
        xSemaphoreGiveRecursive(g_state.mutex);

        if (in_rfid_learn) {
            if (g_state.hw.keypad && keypad4x4_get_key() == 'C') {
                handle_keypad_char('C');
            }
            if ((now - last_rfid_ms) >= 150) {
                last_rfid_ms = now;
                poll_rfid();
            }
            goto loop_delay;
        }

        if (suppress_auth) {
            goto loop_delay;
        }

        /* 8. Kiểm tra trạng thái tạm khóa chống dò mật khẩu (30s) */
        int64_t lockout_rem = 0;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        if (g_state.lockout_until_ms > now) {
            lockout_rem = g_state.lockout_until_ms - now;
        } else if (g_state.lockout_until_ms != 0) {
            g_state.lockout_until_ms = 0;
            last_lockout_sec = -1;
            xSemaphoreGiveRecursive(g_state.mutex);
            show_idle_screen();
            web_broadcast_full_state();
            goto loop_delay;
        }
        xSemaphoreGiveRecursive(g_state.mutex);

        if (lockout_rem > 0) {
            int rem_sec = (int)((lockout_rem + 999) / 1000);
            if (rem_sec != last_lockout_sec) {
                last_lockout_sec = rem_sec;
                char l2[20];
                snprintf(l2, sizeof(l2), "CHO %02d GIAY...", rem_sec);
                smart_door_update_lcd("TAM KHOA AN NINH", l2);
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        /* 7. Quét đồng thời 3 phương thức xác thực: Keypad 4x4, RFID RC522, Vân tay AS608 */
        if (g_state.hw.keypad) {
            const char key = keypad4x4_get_key();
            if (key != '\0') {
                handle_keypad_char(key);
            }
        }

        if ((now - last_rfid_ms) >= 200) {
            last_rfid_ms = now;
            poll_rfid();
        }

        if ((now - last_fp_ms) >= 350) {
            last_fp_ms = now;
            poll_fingerprint();
        }

    loop_delay:
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
