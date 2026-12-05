#include "web_server.h"
#include "app_state.h"
#include "board_pins.h"
#include "cloud_firebase.h"
#include "as608.h"
#include "dfplayer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

static const char *TAG = "WEB_SERVER";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");
extern const char style_css_start[]  asm("_binary_style_css_start");
extern const char style_css_end[]    asm("_binary_style_css_end");
extern const char app_js_start[]           asm("_binary_app_js_start");
extern const char app_js_end[]             asm("_binary_app_js_end");
extern const char firebase_cfg_js_start[]  asm("_binary_firebase_config_js_start");
extern const char firebase_cfg_js_end[]    asm("_binary_firebase_config_js_end");

static httpd_handle_t s_server = NULL;
static EventGroupHandle_t s_wifi_events = NULL;
static esp_netif_t *s_sta_netif = NULL;
static esp_netif_t *s_ap_netif  = NULL;
static bool s_sntp_started      = false;

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define MAX_STA_RETRIES    5

static int s_sta_retry_count = 0;
static volatile bool s_softap_active  = false;
static volatile bool s_wifi_switching = false;
static int64_t s_sta_lost_ms          = 0;
static int64_t s_last_bg_retry_ms     = 0;

/* ===================== WebSocket Async Broadcast ===================== */
static void ws_broadcast_work(void *arg)
{
    char *json_str = (char *)arg;
    if (!json_str) return;
    if (!s_server) {
        free(json_str);
        return;
    }

    size_t fds = CONFIG_LWIP_MAX_SOCKETS;
    int client_fds[CONFIG_LWIP_MAX_SOCKETS];
    if (httpd_get_client_list(s_server, &fds, client_fds) == ESP_OK) {
        httpd_ws_frame_t pkt = {
            .final      = true,
            .fragmented = false,
            .type       = HTTPD_WS_TYPE_TEXT,
            .payload    = (uint8_t *)json_str,
            .len        = strlen(json_str),
        };
        for (size_t i = 0; i < fds; i++) {
            if (httpd_ws_get_fd_info(s_server, client_fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET) {
                httpd_ws_send_frame_async(s_server, client_fds[i], &pkt);
            }
        }
    }
    free(json_str);
}

static void ws_broadcast_cjson(cJSON *root)
{
    if (!root || !s_server) {
        if (root) cJSON_Delete(root);
        return;
    }
    char *printed = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!printed) return;

    if (httpd_queue_work(s_server, ws_broadcast_work, printed) != ESP_OK) {
        free(printed);
    }
}

/* ===================== JSON State Builders ===================== */
static cJSON *build_full_state_json(void)
{
    cJSON *root = cJSON_CreateObject();
    if (!root) return NULL;

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    const int64_t now = app_now_ms();

    int64_t unlock_rem  = (g_state.door_unlocked && g_state.unlock_until_ms > now)
                          ? (g_state.unlock_until_ms - now) : 0;
    int64_t lockout_rem = (g_state.lockout_until_ms > now)
                          ? (g_state.lockout_until_ms - now) : 0;
    int64_t dual_rem    = (g_state.dual_active && g_state.dual_until_ms > now)
                          ? (g_state.dual_until_ms - now) : 0;

    cJSON_AddStringToObject(root, "type", "FULL_SYNC");
    cJSON_AddBoolToObject(root, "doorUnlocked", g_state.door_unlocked);
    cJSON_AddNumberToObject(root, "unlockRemainingMs", (double)unlock_rem);
    cJSON_AddNumberToObject(root, "lockoutRemainingMs", (double)lockout_rem);
    cJSON_AddNumberToObject(root, "wrongAttempts", g_state.wrong_attempts);
    cJSON_AddBoolToObject(root, "dualActive", g_state.dual_active);
    cJSON_AddStringToObject(root, "dualPrompt", g_state.dual_prompt);
    cJSON_AddNumberToObject(root, "dualRemainingMs", (double)dual_rem);
    cJSON_AddBoolToObject(root, "rfidLearnActive", g_state.rfid_learn_mode);
    cJSON_AddBoolToObject(root, "fpEnrollActive", g_state.fp_enroll_pending || g_state.fp_enroll_active);
    cJSON_AddStringToObject(root, "lcd1", g_state.lcd1);
    cJSON_AddStringToObject(root, "lcd2", g_state.lcd2);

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

    cJSON *hw = cJSON_AddObjectToObject(root, "hw");
    cJSON_AddBoolToObject(hw, "lcd", g_state.hw.lcd);
    cJSON_AddBoolToObject(hw, "rc522", g_state.hw.rc522);
    cJSON_AddBoolToObject(hw, "as608", g_state.hw.as608);
    cJSON_AddBoolToObject(hw, "dfplayer", g_state.hw.dfplayer);
    cJSON_AddBoolToObject(hw, "keypad", g_state.hw.keypad);

    cJSON *tele = cJSON_AddObjectToObject(root, "telemetry");
    cJSON_AddStringToObject(tele, "ip", g_state.ip_str);
    cJSON_AddStringToObject(tele, "wifiMode", g_state.wifi_mode_str);
    wifi_ap_record_t ap_info;
    int rssi = (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) ? ap_info.rssi : 0;
    cJSON_AddNumberToObject(tele, "rssi", rssi);
    cJSON_AddNumberToObject(tele, "heap", (double)esp_get_free_heap_size());
    cJSON_AddNumberToObject(tele, "uptimeSec", (double)(now / 1000LL));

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

    cJSON *logs = cJSON_AddArrayToObject(root, "logs");
    for (size_t i = 0; i < g_state.log_count; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "time", g_state.logs[i].time);
        cJSON_AddStringToObject(o, "method", g_state.logs[i].method);
        cJSON_AddStringToObject(o, "user", g_state.logs[i].user);
        cJSON_AddBoolToObject(o, "valid", g_state.logs[i].valid);
        cJSON_AddItemToArray(logs, o);
    }

    xSemaphoreGiveRecursive(g_state.mutex);
    return root;
}

void web_broadcast_full_state(void)
{
    cloud_firebase_mark_dirty();
    ws_broadcast_cjson(build_full_state_json());
}

void web_broadcast_lcd(const char *line1, const char *line2)
{
    cloud_firebase_mark_dirty();
    cJSON *root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "type", "LCD_UPDATE");
    cJSON_AddStringToObject(root, "line1", line1 ? line1 : "");
    cJSON_AddStringToObject(root, "line2", line2 ? line2 : "");
    ws_broadcast_cjson(root);
}

void web_broadcast_access_event(const char *method, const char *user, bool valid,
                                const char *lcd1, const char *lcd2, const char *time_str)
{
    cloud_firebase_enqueue_log(time_str, method, user, valid);
    cJSON *root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "type", "ACCESS_EVENT");
    cJSON_AddStringToObject(root, "method", method ? method : "");
    cJSON_AddStringToObject(root, "user", user ? user : "");
    cJSON_AddBoolToObject(root, "valid", valid);
    cJSON_AddStringToObject(root, "lcd1", lcd1 ? lcd1 : "");
    cJSON_AddStringToObject(root, "lcd2", lcd2 ? lcd2 : "");
    cJSON_AddStringToObject(root, "time", time_str ? time_str : "");
    ws_broadcast_cjson(root);
}

void web_broadcast_rfid_learned(const char *uid)
{
    cloud_firebase_set_rfid_learned(uid);
    cJSON *root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "type", "RFID_SCANNED_LEARN");
    cJSON_AddStringToObject(root, "uid", uid ? uid : "");
    ws_broadcast_cjson(root);
}

void web_broadcast_fp_enroll_status(const char *message, bool done, bool ok)
{
    cloud_firebase_set_enroll_status(message, done, ok);
    cJSON *root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "type", "FP_ENROLL_STATUS");
    cJSON_AddStringToObject(root, "message", message ? message : "");
    cJSON_AddBoolToObject(root, "done", done);
    cJSON_AddBoolToObject(root, "ok", ok);
    ws_broadcast_cjson(root);
}

/* ===================== Unified Command Handler (Local WS + Firebase) ===================== */
void web_handle_command_json(const char *payload)
{
    cJSON *doc = cJSON_Parse(payload);
    if (!doc) return;

    const cJSON *act_item = cJSON_GetObjectItem(doc, "action");
    const char *action = (act_item && cJSON_IsString(act_item)) ? act_item->valuestring : "";

    if (strcmp(action, "GET_STATE") == 0) {
        web_broadcast_full_state();
    } else if (strcmp(action, "REMOTE_UNLOCK") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.lockout_until_ms = 0;
        g_state.dual_active = false;
        g_state.rfid_learn_mode = false;
        g_state.rfid_learn_until_ms = 0;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_record_access("WEB", "Quan tri vien (Mo tu Web)", true,
                                 "MO KHOA TU WEB", "CHOT LY-03 MO");
        web_broadcast_full_state();
    } else if (strcmp(action, "FORCE_LOCK") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        g_state.lockout_until_ms = 0;
        g_state.rfid_learn_mode = false;
        g_state.rfid_learn_until_ms = 0;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_set_lock(false, true);
        smart_door_update_lcd(" SMART DOOR S3  ", "TRANG THAI: KHOA");
        web_broadcast_full_state();
    } else if (strcmp(action, "START_RFID_LEARN") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.dual_active = false;
        g_state.lockout_until_ms = 0;
        g_state.wrong_attempts = 0;
        g_state.fp_enroll_pending = false;
        g_state.rfid_learn_mode = true;
        g_state.rfid_learn_until_ms = app_now_ms() + 45000LL;
        xSemaphoreGiveRecursive(g_state.mutex);
        if (g_state.door_unlocked) {
            smart_door_set_lock(false, false);
        }
        smart_door_update_lcd("CHE DO HOC THE", "MOI QUET THE...");
        web_broadcast_full_state();
        cloud_firebase_mark_dirty();
    } else if (strcmp(action, "CANCEL_LEARN") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.rfid_learn_mode = false;
        g_state.rfid_learn_until_ms = 0;
        xSemaphoreGiveRecursive(g_state.mutex);
        smart_door_update_lcd(" SMART DOOR S3  ", "TRANG THAI: KHOA");
        web_broadcast_full_state();
        cloud_firebase_mark_dirty();
    } else if (strcmp(action, "ADD_RFID") == 0) {
        const cJSON *u = cJSON_GetObjectItem(doc, "uid");
        const cJSON *n = cJSON_GetObjectItem(doc, "name");
        if (cJSON_IsString(u) && cJSON_IsString(n) && u->valuestring[0] != '\0') {
            char norm_uid[24];
            size_t ui = 0;
            for (; u->valuestring[ui] != '\0' && ui < sizeof(norm_uid) - 1; ui++) {
                char ch = u->valuestring[ui];
                if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
                norm_uid[ui] = ch;
            }
            norm_uid[ui] = '\0';

            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            bool dup = false;
            for (size_t i = 0; i < g_state.rfid_count; i++) {
                if (strcmp(g_state.rfid_list[i].uid, norm_uid) == 0) {
                    dup = true;
                    break;
                }
            }
            if (!dup && g_state.rfid_count < MAX_RFID_CARDS) {
                rfid_entry_t *e = &g_state.rfid_list[g_state.rfid_count++];
                strncpy(e->uid, norm_uid, sizeof(e->uid) - 1);
                e->uid[sizeof(e->uid) - 1] = '\0';
                strncpy(e->name, n->valuestring, sizeof(e->name) - 1);
                e->name[sizeof(e->name) - 1] = '\0';
                app_format_time(e->added_at, sizeof(e->added_at));
                storage_save_rfid();
                smart_door_play_audio(TRACK_ENROLL_OK);
            }
            xSemaphoreGiveRecursive(g_state.mutex);
            web_broadcast_full_state();
        }
    } else if (strcmp(action, "DELETE_RFID") == 0) {
        const cJSON *u = cJSON_GetObjectItem(doc, "uid");
        if (cJSON_IsString(u)) {
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            for (size_t i = 0; i < g_state.rfid_count; i++) {
                if (strcmp(g_state.rfid_list[i].uid, u->valuestring) == 0) {
                    memmove(&g_state.rfid_list[i], &g_state.rfid_list[i + 1],
                            (g_state.rfid_count - i - 1) * sizeof(rfid_entry_t));
                    g_state.rfid_count--;
                    storage_save_rfid();
                    break;
                }
            }
            xSemaphoreGiveRecursive(g_state.mutex);
            web_broadcast_full_state();
        }
    } else if (strcmp(action, "ENROLL_FP") == 0) {
        const cJSON *id_j = cJSON_GetObjectItem(doc, "id");
        const cJSON *nm_j = cJSON_GetObjectItem(doc, "name");
        if (cJSON_IsNumber(id_j) && cJSON_IsString(nm_j)) {
            int id = id_j->valueint;
            if (id >= 1 && id <= 162) {
                xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
                g_state.dual_active = false;
                g_state.lockout_until_ms = 0;
                g_state.wrong_attempts = 0;
                g_state.rfid_learn_mode = false;
                g_state.rfid_learn_until_ms = 0;
                g_state.fp_enroll_id = (uint16_t)id;
                strncpy(g_state.fp_enroll_name, nm_j->valuestring, sizeof(g_state.fp_enroll_name) - 1);
                g_state.fp_enroll_name[sizeof(g_state.fp_enroll_name) - 1] = '\0';
                g_state.fp_enroll_pending = true;
                xSemaphoreGiveRecursive(g_state.mutex);
                smart_door_update_lcd("DANG KY VAN TAY", "CHUAN BI QUET...");
                web_broadcast_full_state();
                cloud_firebase_mark_dirty();
            }
        }
    } else if (strcmp(action, "DELETE_FP") == 0) {
        const cJSON *id_j = cJSON_GetObjectItem(doc, "id");
        if (cJSON_IsNumber(id_j)) {
            uint16_t id = (uint16_t)id_j->valueint;
            bool del_ok = as608_delete_model(id);
            ESP_LOGI(TAG, "Delete AS608 model ID #%u: %s", (unsigned)id, del_ok ? "OK" : "failed/missing");
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            for (size_t i = 0; i < g_state.fp_count; i++) {
                if (g_state.fp_list[i].id == id) {
                    memmove(&g_state.fp_list[i], &g_state.fp_list[i + 1],
                            (g_state.fp_count - i - 1) * sizeof(fp_entry_t));
                    g_state.fp_count--;
                    storage_save_fp();
                    break;
                }
            }
            xSemaphoreGiveRecursive(g_state.mutex);
            web_broadcast_full_state();
        }
    } else if (strcmp(action, "SAVE_CONFIG") == 0) {
        const cJSON *cfg = cJSON_GetObjectItem(doc, "config");
        if (cJSON_IsObject(cfg)) {
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            const cJSON *v;
            if ((v = cJSON_GetObjectItem(cfg, "securityMode")) && cJSON_IsNumber(v)) {
                int m = v->valueint;
                if (m >= 1 && m <= 4) g_state.config.security_mode = m;
            }
            if ((v = cJSON_GetObjectItem(cfg, "dualTimeoutSec")) && cJSON_IsNumber(v)) {
                int t = v->valueint;
                if (t < 5) t = 5;
                if (t > 60) t = 60;
                g_state.config.dual_timeout_sec = t;
            }
            if ((v = cJSON_GetObjectItem(cfg, "pinCode")) && cJSON_IsString(v)) {
                size_t plen = strlen(v->valuestring);
                bool digits_only = (plen >= 4 && plen <= 8);
                for (size_t i = 0; i < plen && digits_only; i++) {
                    if (v->valuestring[i] < '0' || v->valuestring[i] > '9') digits_only = false;
                }
                if (digits_only) {
                    strncpy(g_state.config.pin_code, v->valuestring, sizeof(g_state.config.pin_code) - 1);
                    g_state.config.pin_code[sizeof(g_state.config.pin_code) - 1] = '\0';
                }
            }
            if ((v = cJSON_GetObjectItem(cfg, "unlockDurationSec")) && cJSON_IsNumber(v)) {
                /* Giới hạn an toàn cứng <= 10s bảo vệ cuộn dây khóa chốt LY-03 12VDC */
                int d = v->valueint;
                if (d < 1) d = 1;
                if (d > 10) d = 10;
                g_state.config.unlock_duration_sec = d;
            }
            if ((v = cJSON_GetObjectItem(cfg, "maxWrongAttempts")) && cJSON_IsNumber(v)) {
                int w = v->valueint;
                if (w < 3) w = 3;
                if (w > 10) w = 10;
                g_state.config.max_wrong_attempts = w;
            }
            if ((v = cJSON_GetObjectItem(cfg, "audioEnabled")) && cJSON_IsBool(v)) {
                g_state.config.audio_enabled = cJSON_IsTrue(v);
            }
            if ((v = cJSON_GetObjectItem(cfg, "audioVolume")) && cJSON_IsNumber(v)) {
                int vol = v->valueint;
                if (vol < 0) vol = 0;
                if (vol > 30) vol = 30;
                g_state.config.audio_volume = vol;
                dfplayer_set_volume((uint8_t)vol);
            }
            g_state.dual_active = false;
            storage_save_config();
            xSemaphoreGiveRecursive(g_state.mutex);
            smart_door_flash_lcd("DA LUU CAU HINH", "CAP NHAT OK", 2500);
            web_broadcast_full_state();
        }
    } else if (strcmp(action, "PLAY_TRACK") == 0) {
        const cJSON *t = cJSON_GetObjectItem(doc, "track");
        if (cJSON_IsNumber(t)) {
            if (t->valueint == 0) {
                dfplayer_stop();
            } else if (t->valueint >= 1 && t->valueint <= 99) {
                dfplayer_play_track((uint16_t)t->valueint);
            }
        }
    } else if (strcmp(action, "SAVE_WIFI") == 0) {
        const cJSON *s = cJSON_GetObjectItem(doc, "ssid");
        const cJSON *p = cJSON_GetObjectItem(doc, "password");
        if (cJSON_IsString(s) && s->valuestring[0] != '\0') {
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            const bool same_ssid = (strcmp(g_state.config.wifi_ssid, s->valuestring) == 0);
            strncpy(g_state.config.wifi_ssid, s->valuestring, sizeof(g_state.config.wifi_ssid) - 1);
            g_state.config.wifi_ssid[sizeof(g_state.config.wifi_ssid) - 1] = '\0';
            if (cJSON_IsString(p) && p->valuestring[0] != '\0') {
                strncpy(g_state.config.wifi_pass, p->valuestring, sizeof(g_state.config.wifi_pass) - 1);
                g_state.config.wifi_pass[sizeof(g_state.config.wifi_pass) - 1] = '\0';
            } else if (!same_ssid) {
                g_state.config.wifi_pass[0] = '\0';
            }
            storage_save_config();
            g_state.wifi_reconnect_pending = true;
            xSemaphoreGiveRecursive(g_state.mutex);
        }
    } else if (strcmp(action, "SAVE_FIREBASE") == 0) {
        const cJSON *url_j  = cJSON_GetObjectItem(doc, "firebaseUrl");
        const cJSON *auth_j = cJSON_GetObjectItem(doc, "firebaseAuth");
        if (cJSON_IsString(url_j)) {
            xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
            strncpy(g_state.config.firebase_url, url_j->valuestring, sizeof(g_state.config.firebase_url) - 1);
            g_state.config.firebase_url[sizeof(g_state.config.firebase_url) - 1] = '\0';
            if (cJSON_IsString(auth_j)) {
                strncpy(g_state.config.firebase_auth, auth_j->valuestring, sizeof(g_state.config.firebase_auth) - 1);
                g_state.config.firebase_auth[sizeof(g_state.config.firebase_auth) - 1] = '\0';
            }
            storage_save_config();
            xSemaphoreGiveRecursive(g_state.mutex);
            cloud_firebase_mark_dirty();
            web_broadcast_full_state();
        }
    } else if (strcmp(action, "CLEAR_LOGS") == 0) {
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.log_count = 0;
        storage_save_logs();
        xSemaphoreGiveRecursive(g_state.mutex);
        cloud_firebase_request_clear_logs();
        web_broadcast_full_state();
    }

    cJSON_Delete(doc);
}

/* ===================== HTTP & WebSocket Endpoints ===================== */
static esp_err_t index_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html_start, (ssize_t)(index_html_end - index_html_start - 1));
}

static esp_err_t style_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/css; charset=utf-8");
    return httpd_resp_send(req, style_css_start, (ssize_t)(style_css_end - style_css_start - 1));
}

static esp_err_t appjs_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/javascript; charset=utf-8");
    return httpd_resp_send(req, app_js_start, (ssize_t)(app_js_end - app_js_start - 1));
}

static esp_err_t fbcfg_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/javascript; charset=utf-8");
    return httpd_resp_send(req, firebase_cfg_js_start, (ssize_t)(firebase_cfg_js_end - firebase_cfg_js_start - 1));
}

static esp_err_t ws_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        ESP_LOGI(TAG, "WebSocket client connected (fd=%d)", httpd_req_to_sockfd(req));
        web_broadcast_full_state();
        return ESP_OK;
    }

    httpd_ws_frame_t ws_pkt;
    memset(&ws_pkt, 0, sizeof(ws_pkt));
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 0);
    if (ret != ESP_OK || ws_pkt.len == 0 || ws_pkt.len > 2048) {
        return ret;
    }

    char *buf = calloc(1, ws_pkt.len + 1);
    if (!buf) return ESP_ERR_NO_MEM;

    ws_pkt.payload = (uint8_t *)buf;
    ret = httpd_ws_recv_frame(req, &ws_pkt, ws_pkt.len);
    if (ret == ESP_OK && ws_pkt.type == HTTPD_WS_TYPE_TEXT) {
        web_handle_command_json(buf);
    }
    free(buf);
    return ret;
}

static void start_http_server(void)
{
    if (s_server) return;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.max_open_sockets = 7;

    if (httpd_start(&s_server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return;
    }

    const httpd_uri_t uri_index = { .uri = "/",                   .method = HTTP_GET, .handler = index_get_handler };
    const httpd_uri_t uri_html  = { .uri = "/index.html",         .method = HTTP_GET, .handler = index_get_handler };
    const httpd_uri_t uri_css   = { .uri = "/style.css",          .method = HTTP_GET, .handler = style_get_handler };
    const httpd_uri_t uri_js    = { .uri = "/app.js",             .method = HTTP_GET, .handler = appjs_get_handler };
    const httpd_uri_t uri_fbcfg = { .uri = "/firebase-config.js", .method = HTTP_GET, .handler = fbcfg_get_handler };
    const httpd_uri_t uri_ws    = { .uri = "/ws",                 .method = HTTP_GET, .handler = ws_handler, .is_websocket = true };

    httpd_register_uri_handler(s_server, &uri_index);
    httpd_register_uri_handler(s_server, &uri_html);
    httpd_register_uri_handler(s_server, &uri_css);
    httpd_register_uri_handler(s_server, &uri_js);
    httpd_register_uri_handler(s_server, &uri_fbcfg);
    httpd_register_uri_handler(s_server, &uri_ws);

    ESP_LOGI(TAG, "HTTP + WebSocket server started on port %d", config.server_port);
}

/* ===================== Wi-Fi STA + SoftAP Fallback & SNTP ===================== */
static void start_sntp_once(void)
{
    if (s_sntp_started) return;
    setenv("TZ", "ICT-7", 1);
    tzset();
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    s_sntp_started = true;
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        if (!s_softap_active && !s_wifi_switching) {
            esp_wifi_connect();
        }
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_wifi_switching) {
            return;
        }
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        g_state.sta_connected = false;
        xSemaphoreGiveRecursive(g_state.mutex);
        if (s_sta_lost_ms == 0) {
            s_sta_lost_ms = app_now_ms();
        }
        if (!s_softap_active) {
            if (s_sta_retry_count < MAX_STA_RETRIES) {
                s_sta_retry_count++;
                esp_wifi_connect();
            } else {
                xEventGroupSetBits(s_wifi_events, WIFI_FAIL_BIT);
            }
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = (ip_event_got_ip_t *)event_data;
        s_sta_retry_count = 0;
        s_sta_lost_ms = 0;
        xEventGroupClearBits(s_wifi_events, WIFI_FAIL_BIT);
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        snprintf(g_state.ip_str, sizeof(g_state.ip_str), IPSTR, IP2STR(&ev->ip_info.ip));
        strncpy(g_state.wifi_mode_str, "Wi-Fi STA", sizeof(g_state.wifi_mode_str) - 1);
        g_state.sta_connected = true;
        xSemaphoreGiveRecursive(g_state.mutex);
        ESP_LOGI(TAG, "Wi-Fi STA connected, IP: %s", g_state.ip_str);
        start_sntp_once();
        cloud_firebase_mark_dirty();
        xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
    }
}

static void start_softap_fallback(bool keep_sta)
{
    char ssid[33] = "";
    char pass[65] = "";
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(ssid, g_state.config.wifi_ssid, sizeof(ssid) - 1);
    strncpy(pass, g_state.config.wifi_pass, sizeof(pass) - 1);
    xSemaphoreGiveRecursive(g_state.mutex);

    bool enable_apsta = keep_sta && (ssid[0] != '\0');

    wifi_config_t ap_cfg;
    memset(&ap_cfg, 0, sizeof(ap_cfg));
    strncpy((char *)ap_cfg.ap.ssid, DEFAULT_AP_SSID, sizeof(ap_cfg.ap.ssid) - 1);
    strncpy((char *)ap_cfg.ap.password, DEFAULT_AP_PASS, sizeof(ap_cfg.ap.password) - 1);
    ap_cfg.ap.ssid_len         = (uint8_t)strlen(DEFAULT_AP_SSID);
    ap_cfg.ap.channel          = 1;
    ap_cfg.ap.max_connection   = 4;
    ap_cfg.ap.authmode         = WIFI_AUTH_WPA_WPA2_PSK;
    ap_cfg.ap.pmf_cfg.required = false;

    s_wifi_switching = true;
    s_softap_active  = true;
    esp_wifi_stop();
    ESP_ERROR_CHECK(esp_wifi_set_mode(enable_apsta ? WIFI_MODE_APSTA : WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    if (enable_apsta) {
        wifi_config_t sta_cfg;
        memset(&sta_cfg, 0, sizeof(sta_cfg));
        strncpy((char *)sta_cfg.sta.ssid, ssid, sizeof(sta_cfg.sta.ssid) - 1);
        strncpy((char *)sta_cfg.sta.password, pass, sizeof(sta_cfg.sta.password) - 1);
        sta_cfg.sta.threshold.authmode = (pass[0] != '\0') ? WIFI_AUTH_WPA_WPA2_PSK : WIFI_AUTH_OPEN;
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    }
    ESP_ERROR_CHECK(esp_wifi_start());
    s_wifi_switching   = false;
    s_last_bg_retry_ms = app_now_ms();
    xEventGroupClearBits(s_wifi_events, WIFI_FAIL_BIT);

    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(g_state.ip_str, "192.168.4.1", sizeof(g_state.ip_str) - 1);
    strncpy(g_state.wifi_mode_str, "SoftAP", sizeof(g_state.wifi_mode_str) - 1);
    g_state.sta_connected = false;
    xSemaphoreGiveRecursive(g_state.mutex);

    ESP_LOGI(TAG, "SoftAP started (%s): SSID=%s PASS=%s IP=192.168.4.1",
             enable_apsta ? "APSTA" : "AP", DEFAULT_AP_SSID, DEFAULT_AP_PASS);
}

static void connect_wifi_or_ap(void)
{
    char ssid[33] = "";
    char pass[65] = "";
    xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
    strncpy(ssid, g_state.config.wifi_ssid, sizeof(ssid) - 1);
    strncpy(pass, g_state.config.wifi_pass, sizeof(pass) - 1);
    xSemaphoreGiveRecursive(g_state.mutex);

    if (ssid[0] == '\0') {
        start_softap_fallback(false);
        return;
    }

    s_sta_retry_count = 0;
    s_sta_lost_ms     = 0;
    s_softap_active   = false;
    s_wifi_switching  = true;
    xEventGroupClearBits(s_wifi_events, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);

    wifi_config_t sta_cfg;
    memset(&sta_cfg, 0, sizeof(sta_cfg));
    strncpy((char *)sta_cfg.sta.ssid, ssid, sizeof(sta_cfg.sta.ssid) - 1);
    strncpy((char *)sta_cfg.sta.password, pass, sizeof(sta_cfg.sta.password) - 1);
    sta_cfg.sta.threshold.authmode = (pass[0] != '\0') ? WIFI_AUTH_WPA_WPA2_PSK : WIFI_AUTH_OPEN;

    esp_wifi_stop();
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    s_wifi_switching = false;
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_events,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE, pdMS_TO_TICKS(8000));
    if (!(bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGW(TAG, "STA connect failed for '%s', falling back to SoftAP", ssid);
        start_softap_fallback(true);
    }
}

static void wifi_monitor_task(void *arg)
{
    (void)arg;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        if (s_wifi_switching) continue;

        bool sta_ok = false;
        bool has_ssid = false;
        xSemaphoreTakeRecursive(g_state.mutex, portMAX_DELAY);
        sta_ok   = g_state.sta_connected;
        has_ssid = (g_state.config.wifi_ssid[0] != '\0');
        xSemaphoreGiveRecursive(g_state.mutex);

        const int64_t now = app_now_ms();

        /* 1. Đang ở chế độ STA nhưng mất mạng giữa chừng -> tự bật SoftAP dự phòng */
        if (!sta_ok && !s_softap_active) {
            bool failed = (xEventGroupGetBits(s_wifi_events) & WIFI_FAIL_BIT) != 0;
            bool timed_out = (s_sta_lost_ms > 0) && ((now - s_sta_lost_ms) >= 12000);
            if (failed || timed_out) {
                ESP_LOGW(TAG, "Wi-Fi STA lost at runtime -> enabling SoftAP '%s'", DEFAULT_AP_SSID);
                start_softap_fallback(has_ssid);
            }
            continue;
        }

        /* 2. Đang phát SoftAP dự phòng (APSTA) -> thử nối lại Wi-Fi nhà mỗi 30s khi không có máy đang nối AP */
        if (s_softap_active && !sta_ok && has_ssid && (now - s_last_bg_retry_ms) >= 30000) {
            wifi_sta_list_t ap_clients;
            memset(&ap_clients, 0, sizeof(ap_clients));
            esp_wifi_ap_get_sta_list(&ap_clients);
            if (ap_clients.num == 0) {
                s_last_bg_retry_ms = now;
                ESP_LOGI(TAG, "SoftAP idle -> retrying saved Wi-Fi STA in background");
                esp_wifi_connect();
            }
            continue;
        }

        /* 3. Đã nối lại được Wi-Fi nhà trong lúc chạy APSTA -> tắt SoftAP khi không còn client */
        if (s_softap_active && sta_ok) {
            wifi_sta_list_t ap_clients;
            memset(&ap_clients, 0, sizeof(ap_clients));
            esp_wifi_ap_get_sta_list(&ap_clients);
            if (ap_clients.num == 0) {
                if (esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK) {
                    s_softap_active = false;
                    ESP_LOGI(TAG, "STA restored -> turned off fallback SoftAP");
                }
            }
        }
    }
}

void wifi_and_webserver_start(void)
{
    s_wifi_events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    s_sta_netif = esp_netif_create_default_wifi_sta();
    s_ap_netif  = esp_netif_create_default_wifi_ap();
    (void)s_sta_netif;
    (void)s_ap_netif;

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler, NULL, NULL));

    connect_wifi_or_ap();
    start_http_server();
    xTaskCreate(wifi_monitor_task, "wifi_mon", 3072, NULL, 3, NULL);
}

void wifi_apply_new_credentials(void)
{
    connect_wifi_or_ap();
    web_broadcast_full_state();
}
