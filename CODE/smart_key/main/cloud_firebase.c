#include "cloud_firebase.h"
#include "app_state.h"
#include "web_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "FIREBASE";

static QueueHandle_t s_log_queue       = NULL;
static volatile bool s_state_dirty     = true;
static volatile bool s_clear_logs_req  = false;
static double        s_last_cmd_id     = 0;

static char s_last_rfid_uid[24]        = "";
static int64_t s_last_rfid_ts          = 0;

static char s_enroll_msg[96]           = "";
static bool s_enroll_done              = true;
static bool s_enroll_ok                = true;
static int64_t s_enroll_ts             = 0;

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
} http_resp_acc_t;

static esp_err_t http_event_cb(esp_http_client_event_t *evt)
{
    http_resp_acc_t *acc = (http_resp_acc_t *)evt->user_data;
    if (evt->event_id == HTTP_EVENT_ON_DATA && acc && acc->buf && evt->data_len > 0) {
        size_t copy_len = (size_t)evt->data_len;
        if (acc->len + copy_len >= acc->cap) {
            copy_len = (acc->cap > acc->len + 1) ? (acc->cap - acc->len - 1) : 0;
        }
        if (copy_len > 0) {
            memcpy(acc->buf + acc->len, evt->data, copy_len);
            acc->len += copy_len;
            acc->buf[acc->len] = '\0';
        }
    }
    return ESP_OK;
}

static bool build_firebase_url(char *out, size_t out_len, const char *subpath)
{
    char base[160] = "";
    char auth[80]  = "";
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(base, g_state.config.firebase_url, sizeof(base) - 1);
    strncpy(auth, g_state.config.firebase_auth, sizeof(auth) - 1);
    xSemaphoreGiveRecursive(g_state.mutex);

    size_t blen = strlen(base);
    while (blen > 0 && base[blen - 1] == '/') {
        base[--blen] = '\0';
    }
    if (blen < 10 || strncmp(base, "https://", 8) != 0) {
        return false;
    }

    if (auth[0] != '\0') {
        snprintf(out, out_len, "%s/%s.json?auth=%s", base, subpath, auth);
    } else {
        snprintf(out, out_len, "%s/%s.json", base, subpath);
    }
    return true;
}

static int firebase_request(esp_http_client_method_t method, const char *subpath,
                            const char *body, char *resp_buf, size_t resp_cap)
{
    char url[320];
    if (!build_firebase_url(url, sizeof(url), subpath)) {
        return -1;
    }

    http_resp_acc_t acc = { .buf = resp_buf, .cap = resp_cap, .len = 0 };
    if (resp_buf && resp_cap > 0) resp_buf[0] = '\0';

    esp_http_client_config_t cfg = {
        .url               = url,
        .method            = method,
        .timeout_ms        = 6000,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler     = http_event_cb,
        .user_data         = &acc,
        .buffer_size       = 1024,
        .buffer_size_tx    = 1024,
    };

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) return -1;

    if (body) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, body, (int)strlen(body));
    }

    esp_err_t err = esp_http_client_perform(client);
    int status = (err == ESP_OK) ? esp_http_client_get_status_code(client) : -1;
    esp_http_client_cleanup(client);
    return status;
}

static void sync_snapshot_to_cloud(void)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) return;

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    const int64_t now = app_now_ms();

    int64_t unlock_rem  = (g_state.door_unlocked && g_state.unlock_until_ms > now)
                          ? (g_state.unlock_until_ms - now) : 0;
    int64_t lockout_rem = (g_state.lockout_until_ms > now)
                          ? (g_state.lockout_until_ms - now) : 0;
    int64_t dual_rem    = (g_state.dual_active && g_state.dual_until_ms > now)
                          ? (g_state.dual_until_ms - now) : 0;

    cJSON *st = cJSON_AddObjectToObject(root, "state");
    cJSON_AddBoolToObject(st, "online", true);
    cJSON_AddNumberToObject(st, "uptimeSec", (double)(now / 1000LL));
    cJSON_AddNumberToObject(st, "epochSec", (double)time(NULL));
    cJSON *sv_ts = cJSON_CreateObject();
    if (sv_ts) {
        cJSON_AddStringToObject(sv_ts, ".sv", "timestamp");
        cJSON_AddItemToObject(st, "serverTs", sv_ts);
    }
    cJSON_AddBoolToObject(st, "doorUnlocked", g_state.door_unlocked);
    cJSON_AddNumberToObject(st, "unlockRemainingMs", (double)unlock_rem);
    cJSON_AddNumberToObject(st, "lockoutRemainingMs", (double)lockout_rem);
    cJSON_AddNumberToObject(st, "wrongAttempts", g_state.wrong_attempts);
    cJSON_AddBoolToObject(st, "dualActive", g_state.dual_active);
    cJSON_AddStringToObject(st, "dualPrompt", g_state.dual_prompt);
    cJSON_AddNumberToObject(st, "dualRemainingMs", (double)dual_rem);
    cJSON_AddBoolToObject(st, "rfidLearnActive", g_state.rfid_learn_mode);
    cJSON_AddBoolToObject(st, "fpEnrollActive", g_state.fp_enroll_pending || g_state.fp_enroll_active);
    cJSON_AddStringToObject(st, "lcd1", g_state.lcd1);
    cJSON_AddStringToObject(st, "lcd2", g_state.lcd2);
    cJSON_AddStringToObject(st, "ip", g_state.ip_str);

    cJSON *hw = cJSON_AddObjectToObject(st, "hw");
    cJSON_AddBoolToObject(hw, "lcd", g_state.hw.lcd);
    cJSON_AddBoolToObject(hw, "rc522", g_state.hw.rc522);
    cJSON_AddBoolToObject(hw, "as608", g_state.hw.as608);
    cJSON_AddBoolToObject(hw, "dfplayer", g_state.hw.dfplayer);
    cJSON_AddBoolToObject(hw, "keypad", g_state.hw.keypad);

    cJSON *cfg = cJSON_AddObjectToObject(root, "config");
    cJSON_AddNumberToObject(cfg, "securityMode", g_state.config.security_mode);
    cJSON_AddNumberToObject(cfg, "dualTimeoutSec", g_state.config.dual_timeout_sec);
    cJSON_AddStringToObject(cfg, "pinCode", g_state.config.pin_code);
    cJSON_AddNumberToObject(cfg, "unlockDurationSec", g_state.config.unlock_duration_sec);
    cJSON_AddNumberToObject(cfg, "maxWrongAttempts", g_state.config.max_wrong_attempts);
    cJSON_AddBoolToObject(cfg, "audioEnabled", g_state.config.audio_enabled);
    cJSON_AddNumberToObject(cfg, "audioVolume", g_state.config.audio_volume);
    cJSON_AddStringToObject(cfg, "wifiSsid", g_state.config.wifi_ssid);
    cJSON_AddStringToObject(cfg, "firebaseUrl", g_state.config.firebase_url);

    cJSON *cards = cJSON_AddArrayToObject(root, "rfidCards");
    for (size_t i = 0; i < g_state.rfid_count; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "uid", g_state.rfid_list[i].uid);
        cJSON_AddStringToObject(o, "name", g_state.rfid_list[i].name);
        cJSON_AddStringToObject(o, "addedAt", g_state.rfid_list[i].added_at);
        cJSON_AddItemToArray(cards, o);
    }

    cJSON *fps = cJSON_AddArrayToObject(root, "fingerprints");
    for (size_t i = 0; i < g_state.fp_count; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", g_state.fp_list[i].id);
        cJSON_AddStringToObject(o, "name", g_state.fp_list[i].name);
        cJSON_AddStringToObject(o, "addedAt", g_state.fp_list[i].added_at);
        cJSON_AddItemToArray(fps, o);
    }

    if (s_last_rfid_ts > 0) {
        cJSON *rl = cJSON_AddObjectToObject(root, "rfidLearned");
        cJSON_AddStringToObject(rl, "uid", s_last_rfid_uid);
        cJSON_AddNumberToObject(rl, "ts", (double)s_last_rfid_ts);
    }

    if (s_enroll_ts > 0) {
        cJSON *es = cJSON_AddObjectToObject(root, "enrollStatus");
        cJSON_AddStringToObject(es, "message", s_enroll_msg);
        cJSON_AddBoolToObject(es, "done", s_enroll_done);
        cJSON_AddBoolToObject(es, "ok", s_enroll_ok);
        cJSON_AddNumberToObject(es, "ts", (double)s_enroll_ts);
    }

    xSemaphoreGiveRecursive(g_state.mutex);

    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!body) return;

    int status = firebase_request(HTTP_METHOD_PATCH, "smartdoor", body, NULL, 0);
    free(body);

    if (status == 200) {
        s_state_dirty = false;
    } else {
        ESP_LOGW(TAG, "Firebase PATCH smartdoor failed (HTTP %d)", status);
    }
}

static void push_pending_logs_to_cloud(void)
{
    log_entry_t entry;
    while (xQueueReceive(s_log_queue, &entry, 0) == pdTRUE) {
        cJSON *obj = cJSON_CreateObject();
        if (!obj) continue;
        cJSON_AddStringToObject(obj, "time", entry.time);
        cJSON_AddStringToObject(obj, "method", entry.method);
        cJSON_AddStringToObject(obj, "user", entry.user);
        cJSON_AddBoolToObject(obj, "valid", entry.valid);
        cJSON_AddNumberToObject(obj, "ts", (double)time(NULL));

        char *body = cJSON_PrintUnformatted(obj);
        cJSON_Delete(obj);
        if (!body) continue;

        int status = firebase_request(HTTP_METHOD_POST, "smartdoor/logs", body, NULL, 0);
        free(body);
        if (status != 200) {
            ESP_LOGW(TAG, "Firebase POST log failed (HTTP %d)", status);
            break;
        }
    }
}

static void poll_cloud_command(void)
{
    char resp[1024];
    int status = firebase_request(HTTP_METHOD_GET, "smartdoor/command", NULL, resp, sizeof(resp));
    if (status != 200 || resp[0] == '\0' || strcmp(resp, "null") == 0) {
        return;
    }

    cJSON *doc = cJSON_Parse(resp);
    if (!doc) return;

    const cJSON *id_item = cJSON_GetObjectItem(doc, "id");
    const cJSON *act_item = cJSON_GetObjectItem(doc, "action");
    if (cJSON_IsNumber(id_item) && cJSON_IsString(act_item)) {
        double cmd_id = id_item->valuedouble;
        if (cmd_id > 0 && cmd_id != s_last_cmd_id) {
            s_last_cmd_id = cmd_id;
            /* Xóa command trên Firebase trước để tránh thực thi lặp */
            firebase_request(HTTP_METHOD_DELETE, "smartdoor/command", NULL, NULL, 0);
            ESP_LOGI(TAG, "Executing Firebase cloud command: %s (id=%.0f)", act_item->valuestring, cmd_id);
            web_handle_command_json(resp);
            s_state_dirty = true;
        }
    }
    cJSON_Delete(doc);
}

static void firebase_sync_task(void *arg)
{
    (void)arg;
    int64_t last_heartbeat_ms = 0;
    int64_t last_poll_ms      = 0;

    while (true) {
        bool ready = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        ready = g_state.sta_connected && (strncmp(g_state.config.firebase_url, "https://", 8) == 0);
        xSemaphoreGiveRecursive(g_state.mutex);

        if (!ready) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        const int64_t now = app_now_ms();

        if (s_clear_logs_req) {
            if (firebase_request(HTTP_METHOD_DELETE, "smartdoor/logs", NULL, NULL, 0) == 200) {
                s_clear_logs_req = false;
            }
        }

        push_pending_logs_to_cloud();

        if (s_state_dirty || (now - last_heartbeat_ms) >= 15000) {
            sync_snapshot_to_cloud();
            last_heartbeat_ms = app_now_ms();
        }

        if ((now - last_poll_ms) >= 700) {
            poll_cloud_command();
            last_poll_ms = app_now_ms();
        }

        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

void cloud_firebase_start(void)
{
    s_log_queue = xQueueCreate(16, sizeof(log_entry_t));
    xTaskCreate(firebase_sync_task, "firebase_sync", 8192, NULL, 4, NULL);
    ESP_LOGI(TAG, "Firebase Realtime Database sync task started");
}

void cloud_firebase_mark_dirty(void)
{
    s_state_dirty = true;
}

void cloud_firebase_enqueue_log(const char *time_str, const char *method,
                                const char *user, bool valid)
{
    if (!s_log_queue) return;
    log_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    strncpy(entry.time, time_str ? time_str : "", sizeof(entry.time) - 1);
    strncpy(entry.method, method ? method : "", sizeof(entry.method) - 1);
    strncpy(entry.user, user ? user : "", sizeof(entry.user) - 1);
    entry.valid = valid;
    xQueueSend(s_log_queue, &entry, 0);
    s_state_dirty = true;
}

void cloud_firebase_set_rfid_learned(const char *uid)
{
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(s_last_rfid_uid, uid ? uid : "", sizeof(s_last_rfid_uid) - 1);
    s_last_rfid_uid[sizeof(s_last_rfid_uid) - 1] = '\0';
    s_last_rfid_ts = app_now_ms();
    xSemaphoreGiveRecursive(g_state.mutex);
    s_state_dirty = true;
}

void cloud_firebase_set_enroll_status(const char *message, bool done, bool ok)
{
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(s_enroll_msg, message ? message : "", sizeof(s_enroll_msg) - 1);
    s_enroll_msg[sizeof(s_enroll_msg) - 1] = '\0';
    s_enroll_done = done;
    s_enroll_ok   = ok;
    s_enroll_ts   = app_now_ms();
    xSemaphoreGiveRecursive(g_state.mutex);
    s_state_dirty = true;
}

void cloud_firebase_request_clear_logs(void)
{
    s_clear_logs_req = true;
}
