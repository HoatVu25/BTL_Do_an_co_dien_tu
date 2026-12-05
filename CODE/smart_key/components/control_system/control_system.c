#include "control_system.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "as608.h"
#include "cloud_firebase.h"
#include "dfplayer.h"
#include "keypad4x4.h"
#include "lcd1602.h"
#include "rc522.h"

extern int      lenght_password;
extern uint16_t current_finger_id;
extern uint8_t  current_uid[4];

static const char *TAG = "CONTROL_SYS";

/* ==================== CAU HINH MAC DINH & NVS ==================== */

#define DEFAULT_PASSWORD         "1234"
#define DEFAULT_WIFI_SSID        ""
#define DEFAULT_WIFI_PASS        ""
#define DEFAULT_FIREBASE_URL     "https://smartdoor-nhom13-default-rtdb.asia-southeast1.firebasedatabase.app"
#define DEFAULT_FIREBASE_AUTH    ""

#define DEFAULT_UNLOCK_SEC       3
#define LOCK_MAX_SAFE_SEC        10
#define DEFAULT_DUAL_TIMEOUT_SEC 15
#define DEFAULT_MAX_WRONG        5
#define LOCKOUT_DURATION_MS      30000U
#define FEEDBACK_DURATION_MS     2000U
#define DFPLAYER_DEFAULT_VOL     30

#define NVS_NAMESPACE            "smart_key"
#define NVS_KEY_DATA             "sys_cfg"
#define SYS_DATA_MAGIC           0x534B3035UL

typedef struct {
    uint32_t     magic;
    sys_config_t config;
    rfid_card_t  rfid_cards[MAX_RFID_CARDS];
    uint8_t      rfid_count;
    fp_user_t    fp_users[MAX_FP_USERS];
    uint8_t      fp_count;
} sys_data_t;

typedef enum {
    DUAL_NONE = 0,
    DUAL_PIN,
    DUAL_RFID,
    DUAL_FP,
} dual_factor_t;

volatile system_state_t current_state  = IDLE_STATE;
QueueHandle_t           system_queue   = NULL;
QueueHandle_t           lcd_queue      = NULL;
QueueHandle_t           dfplayer_queue = NULL;

static SemaphoreHandle_t s_data_mutex = NULL;
static sys_data_t        s_data;
static bool              s_nvs_ok = false;

static bool              s_lock_is_open = false;
static TickType_t        s_unlock_deadline = 0;

static bool              s_lockout_active = false;
static TickType_t        s_lockout_deadline = 0;
static int               s_wrong_attempts = 0;

static bool              s_dual_active = false;
static dual_factor_t     s_dual_first = DUAL_NONE;
static char              s_dual_prompt[16] = "";
static char              s_dual_user[40] = "";
static TickType_t        s_dual_deadline = 0;

static system_event_t    s_evt;
static system_event_t    s_pending_event = CHANGE_PASSWORD_EVENT;
static bool              s_reset_lcd_pending = false;
static TickType_t        s_reset_lcd_deadline = 0;
static int               s_prev_pwd_len = 0;

/* ==================== TIEN ICH THOI GIAN & NVS ==================== */

void control_system_format_time(char *buf, size_t len)
{
    if (!buf || len == 0) return;
    time_t now = time(NULL);
    struct tm tm_info;
    localtime_r(&now, &tm_info);
    if (tm_info.tm_year + 1900 >= 2024) {
        strftime(buf, len, "%H:%M:%S %d/%m/%Y", &tm_info);
    } else {
        uint32_t sec = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS / 1000U);
        snprintf(buf, len, "Up %02lu:%02lu:%02lu",
                 (unsigned long)(sec / 3600U),
                 (unsigned long)((sec / 60U) % 60U),
                 (unsigned long)(sec % 60U));
    }
}

static uint32_t ticks_remaining_ms(TickType_t now, TickType_t deadline)
{
    int32_t diff = (int32_t)(deadline - now);
    if (diff <= 0) return 0;
    return (uint32_t)((uint64_t)(uint32_t)diff * portTICK_PERIOD_MS);
}

static void storage_save_locked(void)
{
    if (!s_nvs_ok) return;
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, NVS_KEY_DATA, &s_data, sizeof(s_data)) == ESP_OK) {
        nvs_commit(h);
    }
    nvs_close(h);
}

static bool pin_is_valid_str(const char *pin)
{
    if (pin[PIN_MAX_LEN] != '\0') return false;
    size_t len = strlen(pin);
    return len >= PIN_MIN_LEN && len <= PIN_MAX_LEN;
}

static void init_default_data(void)
{
    memset(&s_data, 0, sizeof(s_data));
    s_data.magic = SYS_DATA_MAGIC;
    s_data.config.security_mode       = SEC_MODE_SINGLE;
    s_data.config.dual_timeout_sec    = DEFAULT_DUAL_TIMEOUT_SEC;
    s_data.config.unlock_duration_sec = DEFAULT_UNLOCK_SEC;
    s_data.config.max_wrong_attempts  = DEFAULT_MAX_WRONG;
    s_data.config.audio_enabled       = true;
    s_data.config.audio_volume        = DFPLAYER_DEFAULT_VOL;
    strncpy(s_data.config.password, DEFAULT_PASSWORD, PIN_MAX_LEN);
    strncpy(s_data.config.wifi_ssid, DEFAULT_WIFI_SSID, sizeof(s_data.config.wifi_ssid) - 1);
    strncpy(s_data.config.wifi_pass, DEFAULT_WIFI_PASS, sizeof(s_data.config.wifi_pass) - 1);
    strncpy(s_data.config.firebase_url, DEFAULT_FIREBASE_URL, sizeof(s_data.config.firebase_url) - 1);
    strncpy(s_data.config.firebase_auth, DEFAULT_FIREBASE_AUTH, sizeof(s_data.config.firebase_auth) - 1);
}

static bool storage_init_and_load(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    s_nvs_ok = (err == ESP_OK);
    if (!s_nvs_ok) return false;

    bool loaded = false;
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
        sys_data_t tmp;
        size_t sz = sizeof(tmp);
        if (nvs_get_blob(h, NVS_KEY_DATA, &tmp, &sz) == ESP_OK &&
            sz == sizeof(tmp) &&
            tmp.magic == SYS_DATA_MAGIC &&
            tmp.rfid_count <= MAX_RFID_CARDS &&
            tmp.fp_count <= MAX_FP_USERS &&
            pin_is_valid_str(tmp.config.password)) {
            s_data = tmp;
            loaded = true;
        }
        nvs_close(h);
    }

    if (!loaded) {
        init_default_data();
        storage_save_locked();
        ESP_LOGI(TAG, "Khoi tao NVS mac dinh (PIN=%s, WiFi=%s)",
                 s_data.config.password, s_data.config.wifi_ssid);
    } else {
        ESP_LOGI(TAG, "Tai NVS OK (%u the RFID, %u van tay, mode=%d)",
                 (unsigned)s_data.rfid_count, (unsigned)s_data.fp_count,
                 s_data.config.security_mode);
    }
    return true;
}

static int find_rfid_locked(const uint8_t uid[4])
{
    for (int i = 0; i < (int)s_data.rfid_count; i++) {
        if (memcmp(s_data.rfid_cards[i].uid, uid, 4) == 0) return i;
    }
    return -1;
}

static bool parse_uid_str(const char *str, uint8_t out[4])
{
    if (!str) return false;
    unsigned int b0, b1, b2, b3;
    if (sscanf(str, "%2x:%2x:%2x:%2x", &b0, &b1, &b2, &b3) == 4 ||
        sscanf(str, "%2x-%2x-%2x-%2x", &b0, &b1, &b2, &b3) == 4 ||
        sscanf(str, "%2x %2x %2x %2x", &b0, &b1, &b2, &b3) == 4 ||
        sscanf(str, "%2x%2x%2x%2x", &b0, &b1, &b2, &b3) == 4) {
        out[0] = (uint8_t)b0;
        out[1] = (uint8_t)b1;
        out[2] = (uint8_t)b2;
        out[3] = (uint8_t)b3;
        return true;
    }
    return false;
}

/* ==================== API NVS, KHOA & TRANG THAI ==================== */

void control_system_lock_set(bool open)
{
    const int level = open ? LOCK_ACTIVE_LEVEL : (LOCK_ACTIVE_LEVEL ? 0 : 1);
    gpio_set_level(LOCK_CTRL_GPIO, level);
}

bool control_system_is_locked_out(void)
{
    return s_lockout_active;
}

bool control_system_is_audio_enabled(void)
{
    return true;
}

uint8_t control_system_get_audio_volume(void)
{
    return 30U;
}

bool control_system_check_password(const char *pin)
{
    if (!pin || pin[0] == '\0') return false;
    bool ok = false;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    ok = (strcmp(pin, s_data.config.password) == 0);
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    return ok;
}

bool control_system_change_password(const char *pin)
{
    if (!pin) return false;
    size_t len = strlen(pin);
    if (len < PIN_MIN_LEN || len > PIN_MAX_LEN) return false;

    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    strncpy(s_data.config.password, pin, PIN_MAX_LEN);
    s_data.config.password[PIN_MAX_LEN] = '\0';
    storage_save_locked();
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    cloud_firebase_mark_dirty();
    return true;
}

bool control_system_check_rfid(const uint8_t uid[4])
{
    if (!uid) return false;
    bool ok = false;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    ok = (find_rfid_locked(uid) >= 0);
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    return ok;
}

int control_system_add_rfid_named(const uint8_t uid[4], const char *name)
{
    if (!uid) return -1;
    int res = -2;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    if (find_rfid_locked(uid) >= 0) {
        res = -1;
    } else if (s_data.rfid_count < MAX_RFID_CARDS) {
        rfid_card_t *slot = &s_data.rfid_cards[s_data.rfid_count++];
        memset(slot, 0, sizeof(*slot));
        memcpy(slot->uid, uid, 4);
        if (name && name[0]) {
            snprintf(slot->name, sizeof(slot->name), "%.31s", name);
        } else {
            snprintf(slot->name, sizeof(slot->name), "The #%u", (unsigned)s_data.rfid_count);
        }
        control_system_format_time(slot->added_at, sizeof(slot->added_at));
        storage_save_locked();
        res = 0;
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    if (res == 0) cloud_firebase_mark_dirty();
    return res;
}

int control_system_add_rfid(const uint8_t uid[4])
{
    return control_system_add_rfid_named(uid, NULL);
}

int control_system_add_rfid_str(const char *uid_str, const char *name)
{
    uint8_t uid[4];
    if (!parse_uid_str(uid_str, uid)) return -1;
    return control_system_add_rfid_named(uid, name);
}

int control_system_delete_rfid(const uint8_t uid[4])
{
    if (!uid) return -1;
    int res = -1;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    int idx = find_rfid_locked(uid);
    if (idx >= 0) {
        size_t tail = (size_t)s_data.rfid_count - (size_t)idx - 1U;
        if (tail > 0) {
            memmove(&s_data.rfid_cards[idx], &s_data.rfid_cards[idx + 1], tail * sizeof(rfid_card_t));
        }
        s_data.rfid_count--;
        storage_save_locked();
        res = 0;
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    if (res == 0) cloud_firebase_mark_dirty();
    return res;
}

int control_system_delete_rfid_str(const char *uid_str)
{
    uint8_t uid[4];
    if (!parse_uid_str(uid_str, uid)) return -1;
    return control_system_delete_rfid(uid);
}

void control_system_on_fp_enrolled(uint16_t id, const char *name)
{
    if (id == 0) return;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    int idx = -1;
    for (int i = 0; i < (int)s_data.fp_count; i++) {
        if (s_data.fp_users[i].id == id) { idx = i; break; }
    }
    if (idx < 0 && s_data.fp_count < MAX_FP_USERS) {
        idx = (int)s_data.fp_count++;
    }
    if (idx >= 0) {
        fp_user_t *u = &s_data.fp_users[idx];
        memset(u, 0, sizeof(*u));
        u->id = id;
        if (name && name[0]) {
            snprintf(u->name, sizeof(u->name), "%.31s", name);
        } else {
            snprintf(u->name, sizeof(u->name), "Van tay #%u", (unsigned)id);
        }
        control_system_format_time(u->added_at, sizeof(u->added_at));
        storage_save_locked();
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    cloud_firebase_mark_dirty();
}

void control_system_on_fp_deleted(uint16_t id)
{
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    for (int i = 0; i < (int)s_data.fp_count; i++) {
        if (s_data.fp_users[i].id == id) {
            size_t tail = (size_t)s_data.fp_count - (size_t)i - 1U;
            if (tail > 0) {
                memmove(&s_data.fp_users[i], &s_data.fp_users[i + 1], tail * sizeof(fp_user_t));
            }
            s_data.fp_count--;
            storage_save_locked();
            break;
        }
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    cloud_firebase_mark_dirty();
}

void control_system_get_config(sys_config_t *out)
{
    if (!out) return;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    *out = s_data.config;
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
}

void control_system_apply_config(const sys_config_t *cfg, bool update_wifi, bool update_firebase)
{
    if (!cfg) return;
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    if (cfg->security_mode >= SEC_MODE_SINGLE && cfg->security_mode <= SEC_MODE_DUAL_FP_RFID) {
        s_data.config.security_mode = cfg->security_mode;
    }
    if (cfg->dual_timeout_sec >= 5 && cfg->dual_timeout_sec <= 60) {
        s_data.config.dual_timeout_sec = cfg->dual_timeout_sec;
    }
    if (cfg->unlock_duration_sec >= 1 && cfg->unlock_duration_sec <= LOCK_MAX_SAFE_SEC) {
        s_data.config.unlock_duration_sec = cfg->unlock_duration_sec;
    }
    if (cfg->max_wrong_attempts >= 3 && cfg->max_wrong_attempts <= 10) {
        s_data.config.max_wrong_attempts = cfg->max_wrong_attempts;
    }
    if (cfg->password[0] != '\0' && pin_is_valid_str(cfg->password)) {
        strncpy(s_data.config.password, cfg->password, PIN_MAX_LEN);
        s_data.config.password[PIN_MAX_LEN] = '\0';
    }
    s_data.config.audio_enabled = cfg->audio_enabled;
    if (cfg->audio_volume >= 0 && cfg->audio_volume <= 30) {
        s_data.config.audio_volume = cfg->audio_volume;
    }
    if (update_wifi && cfg->wifi_ssid[0] != '\0') {
        strncpy(s_data.config.wifi_ssid, cfg->wifi_ssid, sizeof(s_data.config.wifi_ssid) - 1);
        s_data.config.wifi_ssid[sizeof(s_data.config.wifi_ssid) - 1] = '\0';
        strncpy(s_data.config.wifi_pass, cfg->wifi_pass, sizeof(s_data.config.wifi_pass) - 1);
        s_data.config.wifi_pass[sizeof(s_data.config.wifi_pass) - 1] = '\0';
    }
    if (update_firebase && strncmp(cfg->firebase_url, "https://", 8) == 0) {
        strncpy(s_data.config.firebase_url, cfg->firebase_url, sizeof(s_data.config.firebase_url) - 1);
        s_data.config.firebase_url[sizeof(s_data.config.firebase_url) - 1] = '\0';
        strncpy(s_data.config.firebase_auth, cfg->firebase_auth, sizeof(s_data.config.firebase_auth) - 1);
        s_data.config.firebase_auth[sizeof(s_data.config.firebase_auth) - 1] = '\0';
    }
    storage_save_locked();
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);

    s_dual_active = false;
    s_dual_first = DUAL_NONE;
    s_dual_prompt[0] = '\0';
    dfplayer_sync_volume();
    cloud_firebase_mark_dirty();
    if (update_wifi) {
        cloud_firebase_request_wifi_reconnect();
    }
}

void control_system_get_snapshot(sys_runtime_snapshot_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    const TickType_t now = xTaskGetTickCount();

    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    out->config     = s_data.config;
    out->rfid_count = s_data.rfid_count;
    memcpy(out->rfid_cards, s_data.rfid_cards, sizeof(out->rfid_cards));
    out->fp_count   = s_data.fp_count;
    memcpy(out->fp_users, s_data.fp_users, sizeof(out->fp_users));

    out->door_unlocked        = s_lock_is_open;
    out->unlock_remaining_ms  = s_lock_is_open ? ticks_remaining_ms(now, s_unlock_deadline) : 0;
    out->lockout_remaining_ms = s_lockout_active ? ticks_remaining_ms(now, s_lockout_deadline) : 0;
    out->wrong_attempts       = s_wrong_attempts;
    out->dual_active          = s_dual_active;
    snprintf(out->dual_prompt, sizeof(out->dual_prompt), "%s", s_dual_prompt);
    out->dual_remaining_ms    = s_dual_active ? ticks_remaining_ms(now, s_dual_deadline) : 0;
    out->rfid_learn_active    = (current_state == RFID_LEARN_STATE);
    out->fp_enroll_active     = (current_state == ADD_FINGERPRINT_STATE);
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);

    lcd1602_get_last_lines(out->lcd1, out->lcd2);
    out->hw_lcd      = lcd1602_is_ready();
    out->hw_rc522    = rc522_is_ready();
    out->hw_as608    = as608_is_ready();
    out->hw_dfplayer = dfplayer_is_ready();
    out->hw_keypad   = keypad4x4_is_ready();
}

/* ==================== DIEU KHIEN TU XA TU CLOUD ==================== */

void control_system_remote_unlock(void)
{
    system_event_t evt = REMOTE_UNLOCK_EVENT;
    if (system_queue) xQueueSend(system_queue, &evt, 0);
}

void control_system_force_lock(void)
{
    if (s_lock_is_open) {
        s_lock_is_open = false;
        control_system_lock_set(false);
        system_event_t evt = DOOR_LOCKED_EVENT;
        if (dfplayer_queue) xQueueSend(dfplayer_queue, &evt, 0);
        if (current_state == VERIFY_STATE && lcd_queue) {
            system_event_t idle = IDLE_EVENT;
            xQueueSend(lcd_queue, &idle, 0);
        }
        cloud_firebase_mark_dirty();
    }
}

static uint16_t find_next_free_fp_id_locked(void)
{
    for (uint16_t id = 1; id <= 162U; id++) {
        bool used = false;
        for (int i = 0; i < (int)s_data.fp_count; i++) {
            if (s_data.fp_users[i].id == id) { used = true; break; }
        }
        if (!used) return id;
    }
    return 1;
}

bool control_system_start_rfid_scan_add(double req_id, const char *name)
{
    if (s_lockout_active || !rc522_is_ready()) {
        cloud_firebase_set_rfid_job(req_id, "error", "", name,
                                    "Dau doc RC522 chua san sang hoac dang tam khoa!", true, false);
        return false;
    }
    if (current_state != VERIFY_STATE &&
        current_state != RFID_LEARN_STATE &&
        current_state != ADD_FINGERPRINT_STATE) {
        cloud_firebase_set_rfid_job(req_id, "error", "", name,
                                    "Thiet bi dang ban thao tac khac, thu lai sau!", true, false);
        return false;
    }
    rc522_set_remote_scan_add(req_id, name);
    current_state = RFID_LEARN_STATE;
    cloud_firebase_set_rfid_job(req_id, "waiting_card", "", name,
                                "Vui long dua the RFID lai gan dau doc (20s)...", false, true);
    if (lcd_queue) {
        system_event_t evt = ADD_RFID_EVENT;
        xQueueSend(lcd_queue, &evt, 0);
    }
    if (dfplayer_queue) {
        system_event_t evt = ADD_RFID_EVENT;
        xQueueSend(dfplayer_queue, &evt, 0);
    }
    cloud_firebase_mark_dirty();
    return true;
}

void control_system_cancel_remote_mode(void)
{
    if (current_state == RFID_LEARN_STATE || current_state == ADD_FINGERPRINT_STATE) {
        current_state = VERIFY_STATE;
        if (lcd_queue) {
            system_event_t idle = IDLE_EVENT;
            xQueueSend(lcd_queue, &idle, 0);
        }
        cloud_firebase_mark_dirty();
    }
}

bool control_system_request_fp_enroll(double req_id, uint16_t id, const char *name)
{
    if (s_lockout_active || !as608_is_ready()) {
        cloud_firebase_set_fp_job(req_id, "error", id, name,
                                  "Cam bien AS608 chua san sang hoac dang tam khoa!", true, false);
        return false;
    }
    if (current_state != VERIFY_STATE &&
        current_state != RFID_LEARN_STATE &&
        current_state != ADD_FINGERPRINT_STATE) {
        cloud_firebase_set_fp_job(req_id, "error", id, name,
                                  "Thiet bi dang ban thao tac khac, thu lai sau!", true, false);
        return false;
    }
    if (id == 0 || id > 162U) {
        if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
        id = find_next_free_fp_id_locked();
        if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    }
    as608_set_remote_enroll(req_id, id, name);
    current_state = ADD_FINGERPRINT_STATE;
    cloud_firebase_set_fp_job(req_id, "waiting_finger_1", id, name,
                              "Buoc 1/2: Dat ngon tay len cam bien...", false, true);
    if (lcd_queue) {
        system_event_t evt = ADD_FINGERPRINT_EVENT;
        xQueueSend(lcd_queue, &evt, 0);
    }
    if (dfplayer_queue) {
        system_event_t evt = ADD_FINGERPRINT_EVENT;
        xQueueSend(dfplayer_queue, &evt, 0);
    }
    cloud_firebase_mark_dirty();
    return true;
}

bool control_system_request_fp_delete(uint16_t id)
{
    if (!as608_is_ready() || id == 0) return false;
    as608_request_remote_delete(id);
    return true;
}

/* ==================== CAC HAM ACTION CUA FSM ==================== */

static void fsm_dispatch(system_event_t evt);

static void send_lcd_event(system_event_t evt)
{
    if (lcd_queue) xQueueSend(lcd_queue, &evt, 0);
}

static void send_audio_event(system_event_t evt)
{
    if (dfplayer_queue) xQueueSend(dfplayer_queue, &evt, 0);
}

static void get_rfid_user_name(const uint8_t uid[4], char *out, size_t cap)
{
    char uid_str[12];
    rc522_uid_to_str(uid, uid_str);
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    int idx = find_rfid_locked(uid);
    if (idx >= 0 && s_data.rfid_cards[idx].name[0]) {
        snprintf(out, cap, "%s (%s)", s_data.rfid_cards[idx].name, uid_str);
    } else {
        snprintf(out, cap, "%s", uid_str);
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
}

static void get_fp_user_name(uint16_t id, char *out, size_t cap)
{
    if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
    for (int i = 0; i < (int)s_data.fp_count; i++) {
        if (s_data.fp_users[i].id == id && s_data.fp_users[i].name[0]) {
            snprintf(out, cap, "%s (ID#%u)", s_data.fp_users[i].name, (unsigned)id);
            xSemaphoreGive(s_data_mutex);
            return;
        }
    }
    if (s_data_mutex) xSemaphoreGive(s_data_mutex);
    snprintf(out, cap, "Van tay ID#%u", (unsigned)id);
}

static void perform_unlock(system_event_t display_evt, const char *method, const char *user)
{
    int dur_sec = s_data.config.unlock_duration_sec;
    if (dur_sec < 1) dur_sec = 1;
    if (dur_sec > LOCK_MAX_SAFE_SEC) dur_sec = LOCK_MAX_SAFE_SEC;

    s_wrong_attempts = 0;
    s_dual_active = false;
    s_dual_first = DUAL_NONE;
    s_dual_prompt[0] = '\0';

    control_system_lock_set(true);
    s_lock_is_open = true;
    s_unlock_deadline = xTaskGetTickCount() + pdMS_TO_TICKS((uint32_t)dur_sec * 1000U);
    s_reset_lcd_pending = false;

    send_lcd_event(display_evt);
    send_audio_event(display_evt);
    cloud_firebase_enqueue_log(method, user, true);
}

static void trigger_dual_step2(dual_factor_t first, const char *user,
                               const char *prompt, system_event_t step2_evt)
{
    int timeout_sec = s_data.config.dual_timeout_sec;
    if (timeout_sec < 5) timeout_sec = 5;
    if (timeout_sec > 60) timeout_sec = 60;

    s_dual_active = true;
    s_dual_first  = first;
    snprintf(s_dual_user, sizeof(s_dual_user), "%.39s", user ? user : "");
    snprintf(s_dual_prompt, sizeof(s_dual_prompt), "%.15s", prompt ? prompt : "");
    s_dual_deadline = xTaskGetTickCount() + pdMS_TO_TICKS((uint32_t)timeout_sec * 1000U);
    s_reset_lcd_pending = false;

    send_lcd_event(step2_evt);
    send_audio_event(step2_evt);
    cloud_firebase_mark_dirty();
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
    cloud_firebase_mark_dirty();
}

static void action_remote_unlock(void)
{
    perform_unlock(REMOTE_UNLOCK_EVENT, "Cloud Web", "Admin (Vercel)");
}

static void action_verify_factor(void)
{
    if (s_lockout_active) return;

    const int mode = s_data.config.security_mode;
    dual_factor_t factor = DUAL_NONE;
    char user_buf[48] = "";
    const char *method_name = "PIN";

    if (s_evt == VERIFY_DONE_EVENT) {
        factor = DUAL_PIN;
        method_name = "PIN";
        snprintf(user_buf, sizeof(user_buf), "Mat khau");
    } else if (s_evt == RFID_EVENT) {
        factor = DUAL_RFID;
        method_name = "RFID";
        get_rfid_user_name(current_uid, user_buf, sizeof(user_buf));
    } else if (s_evt == FINGERPRINT_EVENT) {
        factor = DUAL_FP;
        method_name = "Van tay";
        get_fp_user_name(current_finger_id, user_buf, sizeof(user_buf));
    }

    if (mode == SEC_MODE_SINGLE) {
        perform_unlock(s_evt, method_name, user_buf);
        return;
    }

    /* Kiem tra yeu to co thuoc che do 2FA dang chon khong */
    dual_factor_t f1 = DUAL_FP, f2 = DUAL_PIN;
    const char *m_label = "2FA";
    if (mode == SEC_MODE_DUAL_FP_PIN)        { f1 = DUAL_FP;   f2 = DUAL_PIN;  m_label = "VT+PIN"; }
    else if (mode == SEC_MODE_DUAL_RFID_PIN) { f1 = DUAL_RFID; f2 = DUAL_PIN;  m_label = "RFID+PIN"; }
    else if (mode == SEC_MODE_DUAL_FP_RFID)  { f1 = DUAL_FP;   f2 = DUAL_RFID; m_label = "VT+RFID"; }

    if (factor != f1 && factor != f2) {
        /* Phuong thuc nay khong nam trong cap 2FA hien tai */
        send_lcd_event(VERIFY_FAIL_EVENT);
        send_audio_event(VERIFY_FAIL_EVENT);
        s_reset_lcd_pending = true;
        s_reset_lcd_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(FEEDBACK_DURATION_MS);
        cloud_firebase_enqueue_log(method_name, "Khong dung che do 2FA", false);
        return;
    }

    if (!s_dual_active) {
        dual_factor_t need = (factor == f1) ? f2 : f1;
        if (need == DUAL_PIN) {
            trigger_dual_step2(factor, user_buf, "Nhap PIN", DUAL_STEP2_PIN_EVENT);
        } else if (need == DUAL_FP) {
            trigger_dual_step2(factor, user_buf, "Dat van tay", DUAL_STEP2_FP_EVENT);
        } else {
            trigger_dual_step2(factor, user_buf, "Quet the", DUAL_STEP2_RFID_EVENT);
        }
        return;
    }

    if (factor != s_dual_first) {
        char combined[64];
        snprintf(combined, sizeof(combined), "%.28s + %.28s", s_dual_user, user_buf);
        perform_unlock(s_evt, m_label, combined);
    } else {
        /* Nguoi dung quet lai dung yeu to buoc 1 -> nhac lai voice + LCD buoc 2 */
        dual_factor_t need = (factor == f1) ? f2 : f1;
        if (need == DUAL_PIN) {
            trigger_dual_step2(factor, user_buf, "Nhap PIN", DUAL_STEP2_PIN_EVENT);
        } else if (need == DUAL_FP) {
            trigger_dual_step2(factor, user_buf, "Dat van tay", DUAL_STEP2_FP_EVENT);
        } else {
            trigger_dual_step2(factor, user_buf, "Quet the", DUAL_STEP2_RFID_EVENT);
        }
    }
}

static void action_verify_fail(void)
{
    s_dual_active = false;
    s_dual_first = DUAL_NONE;
    s_dual_prompt[0] = '\0';

    s_wrong_attempts++;
    cloud_firebase_enqueue_log("Xac thuc", "Sai thong tin", false);

    int limit = s_data.config.max_wrong_attempts;
    if (limit < 3) limit = 3;

    if (s_wrong_attempts >= limit) {
        s_wrong_attempts = 0;
        s_lockout_active = true;
        s_lockout_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(LOCKOUT_DURATION_MS);
        s_reset_lcd_pending = false;
        send_lcd_event(LOCKOUT_EVENT);
        send_audio_event(LOCKOUT_EVENT);
        cloud_firebase_mark_dirty();
        return;
    }

    s_reset_lcd_pending = true;
    s_reset_lcd_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(FEEDBACK_DURATION_MS);
    send_lcd_event(VERIFY_FAIL_EVENT);
    send_audio_event(VERIFY_FAIL_EVENT);
}

static void action_wifi_status(void)
{
    s_reset_lcd_pending = true;
    s_reset_lcd_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(4000U);
    send_lcd_event(WIFI_STATUS_EVENT);
}

static void action_feedback(void)
{
    s_reset_lcd_pending = true;
    s_reset_lcd_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(FEEDBACK_DURATION_MS);
    send_lcd_event(s_evt);
    send_audio_event(s_evt);
    cloud_firebase_mark_dirty();
}

static void action_pwd_keypad(void)
{
    if (s_prev_pwd_len == 0 && lenght_password == 0) {
        current_state = VERIFY_STATE;
        send_lcd_event(IDLE_EVENT);
        cloud_firebase_mark_dirty();
        return;
    }
    s_prev_pwd_len = lenght_password;
    send_lcd_event(KEYPAD_EVENT);
}

static void action_cancel(void)
{
    s_reset_lcd_pending = false;
    send_lcd_event(IDLE_EVENT);
    cloud_firebase_mark_dirty();
}

static void action_begin_verify(void)
{
    if (s_lockout_active) {
        current_state = VERIFY_STATE;
        return;
    }
    s_dual_active = false;
    s_dual_first = DUAL_NONE;
    s_dual_prompt[0] = '\0';
    s_pending_event = s_evt;
    s_prev_pwd_len = 0;
    s_reset_lcd_pending = false;
    send_lcd_event(KEYPAD_EVENT);
    send_audio_event(VERIFY_PASSWORD_EVENT);
    cloud_firebase_mark_dirty();
}

static void action_verify_passed(void)
{
    fsm_dispatch(s_pending_event);
}

static const system_fsm_t s_fsm_table[] = {
    /* current_state          event                       action                next_state */
    {VERIFY_STATE,            IDLE_EVENT,                 action_forward_lcd,   VERIFY_STATE},
    {VERIFY_STATE,            KEYPAD_EVENT,               action_forward_lcd,   VERIFY_STATE},
    {VERIFY_STATE,            WIFI_STATUS_EVENT,          action_wifi_status,   VERIFY_STATE},
    {VERIFY_STATE,            REMOTE_UNLOCK_EVENT,        action_remote_unlock, VERIFY_STATE},
    {VERIFY_STATE,            VERIFY_DONE_EVENT,          action_verify_factor, VERIFY_STATE},
    {VERIFY_STATE,            RFID_EVENT,                 action_verify_factor, VERIFY_STATE},
    {VERIFY_STATE,            FINGERPRINT_EVENT,          action_verify_factor, VERIFY_STATE},
    {VERIFY_STATE,            VERIFY_FAIL_EVENT,          action_verify_fail,   VERIFY_STATE},

    {VERIFY_STATE,            CHANGE_PASSWORD_EVENT,      action_begin_verify,  VERIFY_PASSWORD_STATE},
    {VERIFY_STATE,            ADD_FINGERPRINT_EVENT,      action_begin_verify,  VERIFY_PASSWORD_STATE},
    {VERIFY_STATE,            ADD_RFID_EVENT,             action_begin_verify,  VERIFY_PASSWORD_STATE},
    {VERIFY_STATE,            DELETE_RFID_EVENT,          action_begin_verify,  VERIFY_PASSWORD_STATE},

    {VERIFY_PASSWORD_STATE,   KEYPAD_EVENT,               action_pwd_keypad,    VERIFY_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE,   VERIFY_DONE_EVENT,          action_verify_passed, VERIFY_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE,   VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},
    {VERIFY_PASSWORD_STATE,   CHANGE_PASSWORD_EVENT,      action_notify_all,    CHANGE_PASSWORD_STATE},
    {VERIFY_PASSWORD_STATE,   ADD_RFID_EVENT,             action_notify_all,    ADD_RFID_STATE},
    {VERIFY_PASSWORD_STATE,   DELETE_RFID_EVENT,          action_notify_all,    DELETE_RFID_STATE},
    {VERIFY_PASSWORD_STATE,   ADD_FINGERPRINT_EVENT,      action_notify_all,    ADD_FINGERPRINT_STATE},

    {CHANGE_PASSWORD_STATE,   KEYPAD_EVENT,               action_pwd_keypad,    CHANGE_PASSWORD_STATE},
    {CHANGE_PASSWORD_STATE,   CHANGE_PASSWORD_DONE_EVENT, action_feedback,      VERIFY_STATE},
    {CHANGE_PASSWORD_STATE,   DUPLICATE_EVENT,            action_feedback,      VERIFY_STATE},
    {CHANGE_PASSWORD_STATE,   INVALID_PASSWORD_EVENT,     action_feedback,      VERIFY_STATE},
    {CHANGE_PASSWORD_STATE,   VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},

    {ADD_RFID_STATE,          ADD_RFID_DONE_EVENT,        action_feedback,      VERIFY_STATE},
    {ADD_RFID_STATE,          DUPLICATE_EVENT,            action_feedback,      VERIFY_STATE},
    {ADD_RFID_STATE,          VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},
    {ADD_RFID_STATE,          KEYPAD_EVENT,               action_cancel,        VERIFY_STATE},

    {DELETE_RFID_STATE,       DELETE_RFID_DONE_EVENT,     action_feedback,      VERIFY_STATE},
    {DELETE_RFID_STATE,       CARD_NOT_FOUND_EVENT,       action_feedback,      VERIFY_STATE},
    {DELETE_RFID_STATE,       VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},
    {DELETE_RFID_STATE,       KEYPAD_EVENT,               action_cancel,        VERIFY_STATE},

    {ADD_FINGERPRINT_STATE,   FINGERPRINT_STEP2_EVENT,    action_notify_all,    ADD_FINGERPRINT_STATE},
    {ADD_FINGERPRINT_STATE,   FINGERPRINT_DONE_EVENT,     action_feedback,      VERIFY_STATE},
    {ADD_FINGERPRINT_STATE,   DUPLICATE_EVENT,            action_feedback,      VERIFY_STATE},
    {ADD_FINGERPRINT_STATE,   VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},
    {ADD_FINGERPRINT_STATE,   KEYPAD_EVENT,               action_cancel,        VERIFY_STATE},

    {RFID_LEARN_STATE,        ADD_RFID_DONE_EVENT,        action_feedback,      VERIFY_STATE},
    {RFID_LEARN_STATE,        DUPLICATE_EVENT,            action_feedback,      VERIFY_STATE},
    {RFID_LEARN_STATE,        VERIFY_FAIL_EVENT,          action_feedback,      VERIFY_STATE},
    {RFID_LEARN_STATE,        IDLE_EVENT,                 action_cancel,        VERIFY_STATE},
    {RFID_LEARN_STATE,        KEYPAD_EVENT,               action_cancel,        VERIFY_STATE},
};

static void fsm_dispatch(system_event_t evt)
{
    s_evt = evt;
    const size_t n = sizeof(s_fsm_table) / sizeof(s_fsm_table[0]);
    const system_state_t cur = current_state;
    for (size_t i = 0; i < n; i++) {
        if (s_fsm_table[i].current_state == cur && s_fsm_table[i].event == evt) {
            current_state = s_fsm_table[i].next_state;
            if (s_fsm_table[i].action) {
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

    /* 1. IDLE_STATE: Lay du lieu tu NVS va kiem tra ket noi ngoai vi cuc bo */
    bool nvs_ok = storage_init_and_load();

    while (current_state == IDLE_STATE) {
        bool lcd_ok  = lcd1602_is_ready();
        bool kp_ok   = keypad4x4_is_ready();
        bool rfid_ok = rc522_check_connection();
        bool fp_ok   = as608_check_connection();

        if (nvs_ok && lcd_ok && kp_ok && rfid_ok && fp_ok) {
            ESP_LOGI(TAG, "IDLE_STATE OK -> chuyen sang VERIFY_STATE va tao cac task");
            current_state = VERIFY_STATE;
            break;
        }

        char status_line[17];
        snprintf(status_line, sizeof(status_line), "L%d K%d R%d V%d #=BQ",
                 lcd_ok, kp_ok, rfid_ok, fp_ok);
        lcd1602_show("KT KET NOI...", status_line);

        if (keypad4x4_get_key() == '#') {
            ESP_LOGW(TAG, "Bo qua kiem tra ket noi bang '#' -> VERIFY_STATE");
            current_state = VERIFY_STATE;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    /* 1b. Dong bo danh sach van tay da luu san trong Flash AS608 voi NVS */
    if (as608_is_ready()) {
        uint8_t bitmap[32];
        if (as608_read_index_table(bitmap)) {
            bool changed = false;
            if (s_data_mutex) xSemaphoreTake(s_data_mutex, portMAX_DELAY);
            /* Xoa cac muc NVS khong con ton tai trong Flash AS608 */
            for (int i = 0; i < (int)s_data.fp_count; ) {
                uint16_t id = s_data.fp_users[i].id;
                bool exists = (id <= 162U) && ((bitmap[id / 8U] & (1U << (id % 8U))) != 0);
                if (!exists) {
                    size_t tail = (size_t)s_data.fp_count - (size_t)i - 1U;
                    if (tail > 0) {
                        memmove(&s_data.fp_users[i], &s_data.fp_users[i + 1], tail * sizeof(fp_user_t));
                    }
                    s_data.fp_count--;
                    changed = true;
                } else {
                    i++;
                }
            }
            /* Them cac ID da co san trong Flash AS608 nhung chua co trong NVS */
            for (uint16_t id = 1; id <= 162U; id++) {
                if ((bitmap[id / 8U] & (1U << (id % 8U))) == 0) continue;
                bool found = false;
                for (int i = 0; i < (int)s_data.fp_count; i++) {
                    if (s_data.fp_users[i].id == id) { found = true; break; }
                }
                if (!found && s_data.fp_count < MAX_FP_USERS) {
                    fp_user_t *u = &s_data.fp_users[s_data.fp_count++];
                    memset(u, 0, sizeof(*u));
                    u->id = id;
                    snprintf(u->name, sizeof(u->name), "Van tay #%u", (unsigned)id);
                    snprintf(u->added_at, sizeof(u->added_at), "AS608");
                    changed = true;
                }
            }
            if (changed) storage_save_locked();
            uint8_t total_fp = s_data.fp_count;
            if (s_data_mutex) xSemaphoreGive(s_data_mutex);
            ESP_LOGI(TAG, "Dong bo AS608 -> NVS xong (%u van tay)", (unsigned)total_fp);
        }
    }

    /* 2. Vao VERIFY_STATE: Tao cac task thanh phan + Wi-Fi/Firebase chay nen */
    xTaskCreate(keypad_task,      "keypad_task",      4096, NULL, 5, NULL);
    xTaskCreate(lcd_task,         "lcd_task",         4096, NULL, 4, NULL);
    xTaskCreate(fingerprint_task, "fingerprint_task", 4096, NULL, 5, NULL);
    xTaskCreate(rfid_task,        "rfid_task",        4096, NULL, 5, NULL);
    xTaskCreate(dfplayer_task,    "dfplayer_task",    3072, NULL, 4, NULL);
    cloud_firebase_start();

    send_lcd_event(IDLE_EVENT);
    send_audio_event(SYSTEM_READY_EVENT);

    /* 3. Vong lap dieu phoi su kien FSM */
    while (1) {
        if (xQueueReceive(system_queue, &s_evt, pdMS_TO_TICKS(100)) == pdTRUE) {
            fsm_dispatch(s_evt);
        }

        const TickType_t now = xTaskGetTickCount();

        if (s_lock_is_open && (int32_t)(now - s_unlock_deadline) >= 0) {
            s_lock_is_open = false;
            control_system_lock_set(false);
            send_audio_event(DOOR_LOCKED_EVENT);
            fsm_dispatch(IDLE_EVENT);
            cloud_firebase_mark_dirty();
        }

        if (s_lockout_active) {
            static uint32_t s_last_lockout_sec = 0;
            if ((int32_t)(now - s_lockout_deadline) >= 0) {
                s_lockout_active = false;
                s_last_lockout_sec = 0;
                fsm_dispatch(IDLE_EVENT);
                cloud_firebase_mark_dirty();
            } else {
                uint32_t rem_sec = (uint32_t)((s_lockout_deadline - now) * portTICK_PERIOD_MS + 999U) / 1000U;
                if (rem_sec != s_last_lockout_sec) {
                    s_last_lockout_sec = rem_sec;
                    char l2[17];
                    snprintf(l2, sizeof(l2), "WAIT %2lu SEC", (unsigned long)rem_sec);
                    lcd1602_show("SYSTEM LOCKED", l2);
                    cloud_firebase_mark_dirty();
                }
            }
        }

        if (s_dual_active && (int32_t)(now - s_dual_deadline) >= 0) {
            s_dual_active = false;
            s_dual_first = DUAL_NONE;
            s_dual_prompt[0] = '\0';
            if (current_state == VERIFY_STATE) {
                fsm_dispatch(IDLE_EVENT);
            }
            cloud_firebase_mark_dirty();
        }

        if (s_reset_lcd_pending && (int32_t)(now - s_reset_lcd_deadline) >= 0) {
            s_reset_lcd_pending = false;
            if (current_state == VERIFY_STATE && !s_lockout_active) {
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
    if (err != ESP_OK) return err;
    control_system_lock_set(false);

    if (!s_data_mutex)   s_data_mutex   = xSemaphoreCreateMutex();
    if (!system_queue)   system_queue   = xQueueCreate(16, sizeof(system_event_t));
    if (!lcd_queue)      lcd_queue      = xQueueCreate(10, sizeof(system_event_t));
    if (!dfplayer_queue) dfplayer_queue = xQueueCreate(10, sizeof(system_event_t));

    if (!s_data_mutex || !system_queue || !lcd_queue || !dfplayer_queue) {
        ESP_LOGE(TAG, "Khong du bo nho tao queue/mutex");
        return ESP_ERR_NO_MEM;
    }

    lcd1602_init(LCD_SDA_GPIO, LCD_SCL_GPIO, LCD_I2C_ADDR);
    keypad4x4_init();
    rc522_init(RFID_CS_GPIO, RFID_MOSI_GPIO, RFID_SCK_GPIO, RFID_MISO_GPIO, RFID_RST_GPIO);
    as608_init(AS608_RX_GPIO, AS608_TX_GPIO);
    if (dfplayer_init(DFPLAYER_RX_GPIO, DFPLAYER_TX_GPIO) == ESP_OK) {
        dfplayer_set_volume(DFPLAYER_DEFAULT_VOL);
    }

    return ESP_OK;
}

void control_system_run(void)
{
    xTaskCreate(fsm_task, "fsm_task", 6144, NULL, 6, NULL);
}
