#include "cloud_firebase.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "ble_prov.h"
#include "control_system.h"
#include "dfplayer.h"
#include "rc522.h"

static const char *TAG = "FIREBASE";

typedef struct {
    char time[24];
    char method[24];
    char user[40];
    bool valid;
} cloud_log_entry_t;

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
} http_resp_acc_t;

static bool              s_started            = false;
static bool              s_sntp_started       = false;
static SemaphoreHandle_t s_cloud_mutex        = NULL;
static QueueHandle_t     s_log_queue          = NULL;

static volatile bool     s_sta_connected      = false;
static volatile bool     s_state_dirty        = true;
static volatile bool     s_clear_logs_req     = false;
static volatile bool     s_wifi_reconnect_req = false;
static double            s_last_cmd_id        = 0;

static char              s_ip_str[20]         = "";

typedef struct {
    double   req_id;
    int64_t  ts;
    char     phase[24];
    uint16_t fp_id;
    char     name[32];
    char     message[96];
    bool     done;
    bool     ok;
} fp_job_state_t;

typedef struct {
    double  req_id;
    int64_t ts;
    char    phase[24];
    char    uid[20];
    char    name[32];
    char    message[96];
    bool    done;
    bool    ok;
} rfid_job_state_t;

static fp_job_state_t    s_fp_job             = {0};
static rfid_job_state_t  s_rfid_job           = {0};

static sys_runtime_snapshot_t s_snap;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000LL;
}

static void start_sntp_once(void)
{
    if (s_sntp_started) return;
    s_sntp_started = true;
    setenv("TZ", "ICT-7", 1);
    tzset();
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    ESP_LOGI(TAG, "SNTP started (TZ=ICT-7)");
}

static void wifi_apply_config_and_connect(bool reconnect)
{
    sys_config_t cfg;
    control_system_get_config(&cfg);
    if (cfg.wifi_ssid[0] == '\0') {
        ESP_LOGW(TAG, "Wi-Fi SSID rong, chay che do offline");
        return;
    }

    wifi_config_t wcfg;
    memset(&wcfg, 0, sizeof(wcfg));
    strncpy((char *)wcfg.sta.ssid, cfg.wifi_ssid, sizeof(wcfg.sta.ssid) - 1);
    strncpy((char *)wcfg.sta.password, cfg.wifi_pass, sizeof(wcfg.sta.password) - 1);
    wcfg.sta.threshold.authmode = (cfg.wifi_pass[0] != '\0') ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    if (reconnect) {
        esp_wifi_disconnect();
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_config(WIFI_IF_STA, &wcfg));
    if (reconnect) {
        esp_wifi_connect();
    }
    ESP_LOGI(TAG, "Wi-Fi STA target SSID: %s", cfg.wifi_ssid);
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_sta_connected = false;
        if (s_cloud_mutex) {
            xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
            s_ip_str[0] = '\0';
            xSemaphoreGive(s_cloud_mutex);
        }
        const wifi_event_sta_disconnected_t *d = (const wifi_event_sta_disconnected_t *)data;
        ble_prov_notify_wifi_failed(d ? d->reason : 0);
        ESP_LOGW(TAG, "Wi-Fi disconnected");
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *evt = (const ip_event_got_ip_t *)data;
        if (s_cloud_mutex) {
            xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
            snprintf(s_ip_str, sizeof(s_ip_str), IPSTR, IP2STR(&evt->ip_info.ip));
            xSemaphoreGive(s_cloud_mutex);
        }
        s_sta_connected = true;
        s_state_dirty = true;
        ESP_LOGI(TAG, "Wi-Fi connected, IP: %s", s_ip_str);
        ble_prov_notify_wifi_connected(s_ip_str);
        start_sntp_once();
    }
}

static ble_prov_result_t ble_apply_wifi(const char *ssid, const char *pass, const char *pin)
{
    sys_config_t cfg;
    control_system_get_config(&cfg);
    if (strcmp(pin, cfg.password) != 0) return BLE_PROV_BAD_PIN;

    snprintf(cfg.wifi_ssid, sizeof(cfg.wifi_ssid), "%s", ssid);
    snprintf(cfg.wifi_pass, sizeof(cfg.wifi_pass), "%s", pass);
    ESP_LOGI(TAG, "Nhan Wi-Fi qua BLE: SSID=%s", cfg.wifi_ssid);
    control_system_apply_config(&cfg, true, false); /* luu NVS + ket noi lai */
    return BLE_PROV_OK;
}

static void ble_state_changed(bool active)
{
    /* Bao len LCD: bat BLE -> man hinh huong dan; tat BLE -> ve man hinh nhap PIN */
    system_event_t evt = active ? BLE_PAIRING_EVENT : IDLE_EVENT;
    if (lcd_queue) xQueueSend(lcd_queue, &evt, 0);
    cloud_firebase_mark_dirty();
}

static esp_err_t wifi_sta_init(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init_cfg);
    if (err != ESP_OK) return err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK_WITHOUT_ABORT(
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_mode(WIFI_MODE_STA));
    wifi_apply_config_and_connect(false);
    return esp_wifi_start();
}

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
    sys_config_t cfg;
    control_system_get_config(&cfg);

    size_t blen = strlen(cfg.firebase_url);
    while (blen > 0 && cfg.firebase_url[blen - 1] == '/') {
        cfg.firebase_url[--blen] = '\0';
    }
    if (blen < 10 || strncmp(cfg.firebase_url, "https://", 8) != 0) {
        return false;
    }

    if (cfg.firebase_auth[0] != '\0') {
        snprintf(out, out_len, "%s/%s.json?auth=%s", cfg.firebase_url, subpath, cfg.firebase_auth);
    } else {
        snprintf(out, out_len, "%s/%s.json", cfg.firebase_url, subpath);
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
    control_system_get_snapshot(&s_snap);

    cJSON *root = cJSON_CreateObject();
    if (!root) return;

    char ip_copy[20] = "";
    fp_job_state_t fp_job_copy;
    rfid_job_state_t rfid_job_copy;

    xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
    strncpy(ip_copy, s_ip_str, sizeof(ip_copy) - 1);
    fp_job_copy = s_fp_job;
    rfid_job_copy = s_rfid_job;
    xSemaphoreGive(s_cloud_mutex);

    cJSON *st = cJSON_AddObjectToObject(root, "state");
    cJSON_AddBoolToObject(st, "online", true);
    cJSON_AddNumberToObject(st, "uptimeSec", (double)(now_ms() / 1000LL));
    cJSON_AddNumberToObject(st, "epochSec", (double)time(NULL));
    cJSON_AddBoolToObject(st, "doorUnlocked", s_snap.door_unlocked);
    cJSON_AddNumberToObject(st, "unlockRemainingMs", (double)s_snap.unlock_remaining_ms);
    cJSON_AddNumberToObject(st, "lockoutRemainingMs", (double)s_snap.lockout_remaining_ms);
    cJSON_AddNumberToObject(st, "wrongAttempts", s_snap.wrong_attempts);
    cJSON_AddBoolToObject(st, "dualActive", s_snap.dual_active);
    cJSON_AddStringToObject(st, "dualPrompt", s_snap.dual_prompt);
    cJSON_AddNumberToObject(st, "dualRemainingMs", (double)s_snap.dual_remaining_ms);
    cJSON_AddBoolToObject(st, "rfidLearnActive", s_snap.rfid_learn_active);
    cJSON_AddBoolToObject(st, "fpEnrollActive", s_snap.fp_enroll_active);
    cJSON_AddStringToObject(st, "lcd1", s_snap.lcd1);
    cJSON_AddStringToObject(st, "lcd2", s_snap.lcd2);
    cJSON_AddStringToObject(st, "ip", ip_copy);

    cJSON *hw = cJSON_AddObjectToObject(st, "hw");
    cJSON_AddBoolToObject(hw, "lcd", s_snap.hw_lcd);
    cJSON_AddBoolToObject(hw, "rc522", s_snap.hw_rc522);
    cJSON_AddBoolToObject(hw, "as608", s_snap.hw_as608);
    cJSON_AddBoolToObject(hw, "dfplayer", s_snap.hw_dfplayer);
    cJSON_AddBoolToObject(hw, "keypad", s_snap.hw_keypad);

    cJSON *cfg = cJSON_AddObjectToObject(root, "config");
    cJSON_AddNumberToObject(cfg, "securityMode", s_snap.config.security_mode);
    cJSON_AddNumberToObject(cfg, "dualTimeoutSec", s_snap.config.dual_timeout_sec);
    cJSON_AddStringToObject(cfg, "pinCode", s_snap.config.password);
    cJSON_AddNumberToObject(cfg, "unlockDurationSec", s_snap.config.unlock_duration_sec);
    cJSON_AddNumberToObject(cfg, "maxWrongAttempts", s_snap.config.max_wrong_attempts);
    cJSON_AddBoolToObject(cfg, "audioEnabled", s_snap.config.audio_enabled);
    cJSON_AddNumberToObject(cfg, "audioVolume", s_snap.config.audio_volume);
    cJSON_AddStringToObject(cfg, "wifiSsid", s_snap.config.wifi_ssid);
    cJSON_AddStringToObject(cfg, "firebaseUrl", s_snap.config.firebase_url);

    cJSON *cards = cJSON_AddArrayToObject(root, "rfidCards");
    for (uint8_t i = 0; i < s_snap.rfid_count; i++) {
        char uid_str[12];
        rc522_uid_to_str(s_snap.rfid_cards[i].uid, uid_str);
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "uid", uid_str);
        cJSON_AddStringToObject(o, "name", s_snap.rfid_cards[i].name);
        cJSON_AddStringToObject(o, "addedAt", s_snap.rfid_cards[i].added_at);
        cJSON_AddItemToArray(cards, o);
    }

    cJSON *fps = cJSON_AddArrayToObject(root, "fingerprints");
    for (uint8_t i = 0; i < s_snap.fp_count; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", s_snap.fp_users[i].id);
        cJSON_AddStringToObject(o, "name", s_snap.fp_users[i].name);
        cJSON_AddStringToObject(o, "addedAt", s_snap.fp_users[i].added_at);
        cJSON_AddItemToArray(fps, o);
    }

    if (fp_job_copy.req_id > 0) {
        cJSON *fj = cJSON_AddObjectToObject(root, "fpJob");
        cJSON_AddNumberToObject(fj, "reqId", fp_job_copy.req_id);
        cJSON_AddStringToObject(fj, "phase", fp_job_copy.phase);
        cJSON_AddNumberToObject(fj, "id", fp_job_copy.fp_id);
        cJSON_AddStringToObject(fj, "name", fp_job_copy.name);
        cJSON_AddStringToObject(fj, "message", fp_job_copy.message);
        cJSON_AddBoolToObject(fj, "done", fp_job_copy.done);
        cJSON_AddBoolToObject(fj, "ok", fp_job_copy.ok);

        /* Tuong thich nguoc voi ban Web cu chua redeploy */
        cJSON *es = cJSON_AddObjectToObject(root, "enrollStatus");
        cJSON_AddStringToObject(es, "message", fp_job_copy.message);
        cJSON_AddBoolToObject(es, "done", fp_job_copy.done);
        cJSON_AddBoolToObject(es, "ok", fp_job_copy.ok);
        cJSON_AddNumberToObject(es, "ts", (double)fp_job_copy.ts);
    }

    if (rfid_job_copy.req_id > 0) {
        cJSON *rj = cJSON_AddObjectToObject(root, "rfidJob");
        cJSON_AddNumberToObject(rj, "reqId", rfid_job_copy.req_id);
        cJSON_AddStringToObject(rj, "phase", rfid_job_copy.phase);
        cJSON_AddStringToObject(rj, "uid", rfid_job_copy.uid);
        cJSON_AddStringToObject(rj, "name", rfid_job_copy.name);
        cJSON_AddStringToObject(rj, "message", rfid_job_copy.message);
        cJSON_AddBoolToObject(rj, "done", rfid_job_copy.done);
        cJSON_AddBoolToObject(rj, "ok", rfid_job_copy.ok);

        if (rfid_job_copy.uid[0] != '\0') {
            cJSON *rl = cJSON_AddObjectToObject(root, "rfidLearned");
            cJSON_AddStringToObject(rl, "uid", rfid_job_copy.uid);
            cJSON_AddNumberToObject(rl, "ts", (double)rfid_job_copy.ts);
        }
    }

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
    cloud_log_entry_t entry;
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

static void handle_cloud_command(const cJSON *doc, const char *action, double cmd_id)
{
    const cJSON *req_item = cJSON_GetObjectItem(doc, "reqId");
    const double req_id = cJSON_IsNumber(req_item) ? req_item->valuedouble : cmd_id;

    if (strcmp(action, "GET_STATE") == 0) {
        s_state_dirty = true;
    } else if (strcmp(action, "REMOTE_UNLOCK") == 0) {
        control_system_remote_unlock();
    } else if (strcmp(action, "FORCE_LOCK") == 0) {
        control_system_force_lock();
    } else if (strcmp(action, "CLEAR_LOGS") == 0) {
        s_clear_logs_req = true;
    } else if (strcmp(action, "SCAN_ADD_RFID") == 0 || strcmp(action, "START_RFID_LEARN") == 0) {
        const cJSON *name = cJSON_GetObjectItem(doc, "name");
        control_system_start_rfid_scan_add(req_id, cJSON_IsString(name) ? name->valuestring : "");
    } else if (strcmp(action, "CANCEL_JOB") == 0 || strcmp(action, "CANCEL_LEARN") == 0) {
        control_system_cancel_remote_mode();
    } else if (strcmp(action, "ADD_RFID") == 0) {
        const cJSON *uid  = cJSON_GetObjectItem(doc, "uid");
        const cJSON *name = cJSON_GetObjectItem(doc, "name");
        if (cJSON_IsString(uid)) {
            control_system_add_rfid_str(uid->valuestring, cJSON_IsString(name) ? name->valuestring : "");
        }
    } else if (strcmp(action, "DELETE_RFID") == 0) {
        const cJSON *uid = cJSON_GetObjectItem(doc, "uid");
        if (cJSON_IsString(uid)) {
            control_system_delete_rfid_str(uid->valuestring);
        }
    } else if (strcmp(action, "ENROLL_FP") == 0) {
        const cJSON *fp_id_item = cJSON_GetObjectItem(doc, "fpId");
        if (!cJSON_IsNumber(fp_id_item)) fp_id_item = cJSON_GetObjectItem(doc, "id");
        const cJSON *name = cJSON_GetObjectItem(doc, "name");
        uint16_t fp_id = (cJSON_IsNumber(fp_id_item) && fp_id_item->valueint >= 1 && fp_id_item->valueint <= 162)
                         ? (uint16_t)fp_id_item->valueint : 0;
        control_system_request_fp_enroll(req_id, fp_id, cJSON_IsString(name) ? name->valuestring : "");
    } else if (strcmp(action, "DELETE_FP") == 0) {
        const cJSON *fp_id_item = cJSON_GetObjectItem(doc, "fpId");
        if (!cJSON_IsNumber(fp_id_item)) fp_id_item = cJSON_GetObjectItem(doc, "id");
        if (cJSON_IsNumber(fp_id_item) && fp_id_item->valueint >= 1 && fp_id_item->valueint <= 162) {
            control_system_request_fp_delete((uint16_t)fp_id_item->valueint);
        }
    } else if (strcmp(action, "PLAY_TRACK") == 0) {
        const cJSON *tr = cJSON_GetObjectItem(doc, "track");
        if (cJSON_IsNumber(tr) && tr->valueint >= 1 && tr->valueint <= 999) {
            dfplayer_request_play_track((uint16_t)tr->valueint);
        }
    } else if (strcmp(action, "SAVE_CONFIG") == 0) {
        const cJSON *c = cJSON_GetObjectItem(doc, "config");
        if (!cJSON_IsObject(c)) c = doc;
        sys_config_t cfg;
        control_system_get_config(&cfg);
        const cJSON *v;
        if (cJSON_IsNumber((v = cJSON_GetObjectItem(c, "securityMode"))))      cfg.security_mode       = v->valueint;
        if (cJSON_IsNumber((v = cJSON_GetObjectItem(c, "dualTimeoutSec"))))    cfg.dual_timeout_sec    = v->valueint;
        if (cJSON_IsString((v = cJSON_GetObjectItem(c, "pinCode"))))           strncpy(cfg.password, v->valuestring, sizeof(cfg.password) - 1);
        if (cJSON_IsNumber((v = cJSON_GetObjectItem(c, "unlockDurationSec")))) cfg.unlock_duration_sec = v->valueint;
        if (cJSON_IsNumber((v = cJSON_GetObjectItem(c, "maxWrongAttempts"))))  cfg.max_wrong_attempts  = v->valueint;
        if (cJSON_IsBool((v = cJSON_GetObjectItem(c, "audioEnabled"))))        cfg.audio_enabled       = cJSON_IsTrue(v);
        if (cJSON_IsNumber((v = cJSON_GetObjectItem(c, "audioVolume"))))       cfg.audio_volume        = v->valueint;
        cfg.password[sizeof(cfg.password) - 1] = '\0';
        control_system_apply_config(&cfg, false, false);
    } else if (strcmp(action, "SAVE_WIFI") == 0) {
        const cJSON *ssid = cJSON_GetObjectItem(doc, "ssid");
        const cJSON *pass = cJSON_GetObjectItem(doc, "password");
        if (cJSON_IsString(ssid) && ssid->valuestring[0] != '\0') {
            sys_config_t cfg;
            control_system_get_config(&cfg);
            strncpy(cfg.wifi_ssid, ssid->valuestring, sizeof(cfg.wifi_ssid) - 1);
            cfg.wifi_ssid[sizeof(cfg.wifi_ssid) - 1] = '\0';
            strncpy(cfg.wifi_pass, cJSON_IsString(pass) ? pass->valuestring : "", sizeof(cfg.wifi_pass) - 1);
            cfg.wifi_pass[sizeof(cfg.wifi_pass) - 1] = '\0';
            control_system_apply_config(&cfg, true, false);
        }
    } else if (strcmp(action, "SAVE_FIREBASE") == 0) {
        const cJSON *url  = cJSON_GetObjectItem(doc, "firebaseUrl");
        const cJSON *auth = cJSON_GetObjectItem(doc, "firebaseAuth");
        if (cJSON_IsString(url)) {
            sys_config_t cfg;
            control_system_get_config(&cfg);
            strncpy(cfg.firebase_url, url->valuestring, sizeof(cfg.firebase_url) - 1);
            cfg.firebase_url[sizeof(cfg.firebase_url) - 1] = '\0';
            if (cJSON_IsString(auth)) {
                strncpy(cfg.firebase_auth, auth->valuestring, sizeof(cfg.firebase_auth) - 1);
                cfg.firebase_auth[sizeof(cfg.firebase_auth) - 1] = '\0';
            }
            control_system_apply_config(&cfg, false, true);
        }
    } else {
        ESP_LOGW(TAG, "Unknown cloud command: %s", action);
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

    const cJSON *id_item  = cJSON_GetObjectItem(doc, "cmdId");
    if (!cJSON_IsNumber(id_item)) id_item = cJSON_GetObjectItem(doc, "id");
    const cJSON *act_item = cJSON_GetObjectItem(doc, "action");
    if (cJSON_IsNumber(id_item) && cJSON_IsString(act_item)) {
        double cmd_id = id_item->valuedouble;
        if (cmd_id > 0 && cmd_id != s_last_cmd_id) {
            s_last_cmd_id = cmd_id;
            firebase_request(HTTP_METHOD_DELETE, "smartdoor/command", NULL, NULL, 0);
            ESP_LOGI(TAG, "Cloud command: %s (cmdId=%.0f)", act_item->valuestring, cmd_id);
            handle_cloud_command(doc, act_item->valuestring, cmd_id);
            s_state_dirty = true;
        }
    }
    cJSON_Delete(doc);
}

static void firebase_sync_task(void *arg)
{
    (void)arg;
    esp_err_t werr = wifi_sta_init();
    if (werr != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi STA init failed: %s (tiep tuc chay offline)", esp_err_to_name(werr));
    }

    ble_prov_start(ble_apply_wifi, ble_state_changed); /* BLE tat; giu phim # 3s de bat */

    int64_t last_heartbeat_ms = 0;
    int64_t last_poll_ms      = 0;
    int64_t last_reconn_ms    = 0;

    while (true) {
        if (s_wifi_reconnect_req) {
            s_wifi_reconnect_req = false;
            wifi_apply_config_and_connect(true);
            last_reconn_ms = now_ms();
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        const int64_t now = now_ms();

        if (!s_sta_connected) {
            if ((now - last_reconn_ms) >= 5000) {
                last_reconn_ms = now;
                esp_wifi_connect();
            }
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        if (s_clear_logs_req) {
            if (firebase_request(HTTP_METHOD_DELETE, "smartdoor/logs", NULL, NULL, 0) == 200) {
                s_clear_logs_req = false;
            }
        }

        push_pending_logs_to_cloud();

        if (s_state_dirty || (now - last_heartbeat_ms) >= 15000) {
            sync_snapshot_to_cloud();
            last_heartbeat_ms = now_ms();
        }

        if ((now - last_poll_ms) >= 700) {
            poll_cloud_command();
            last_poll_ms = now_ms();
        }

        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

void cloud_firebase_start(void)
{
    if (s_started) return;
    s_started = true;

    s_cloud_mutex = xSemaphoreCreateMutex();
    s_log_queue   = xQueueCreate(16, sizeof(cloud_log_entry_t));

    xTaskCreate(firebase_sync_task, "firebase_sync", 8192, NULL, 4, NULL);
    ESP_LOGI(TAG, "Cloud Firebase sync task started");
}

void cloud_firebase_mark_dirty(void)
{
    s_state_dirty = true;
}

void cloud_firebase_enqueue_log(const char *method, const char *user, bool valid)
{
    if (!s_log_queue) return;
    cloud_log_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    control_system_format_time(entry.time, sizeof(entry.time));
    strncpy(entry.method, method ? method : "", sizeof(entry.method) - 1);
    strncpy(entry.user, user ? user : "", sizeof(entry.user) - 1);
    entry.valid = valid;
    xQueueSend(s_log_queue, &entry, 0);
    s_state_dirty = true;
}

void cloud_firebase_set_fp_job(double req_id, const char *phase, uint16_t fp_id,
                               const char *name, const char *message, bool done, bool ok)
{
    if (!s_cloud_mutex || req_id <= 0) return;
    xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
    s_fp_job.req_id = req_id;
    s_fp_job.ts = now_ms();
    snprintf(s_fp_job.phase, sizeof(s_fp_job.phase), "%.23s", phase ? phase : "");
    s_fp_job.fp_id = fp_id;
    snprintf(s_fp_job.name, sizeof(s_fp_job.name), "%.31s", name ? name : "");
    snprintf(s_fp_job.message, sizeof(s_fp_job.message), "%.95s", message ? message : "");
    s_fp_job.done = done;
    s_fp_job.ok   = ok;
    xSemaphoreGive(s_cloud_mutex);
    s_state_dirty = true;
}

void cloud_firebase_set_rfid_job(double req_id, const char *phase, const char *uid,
                                 const char *name, const char *message, bool done, bool ok)
{
    if (!s_cloud_mutex || req_id <= 0) return;
    xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
    s_rfid_job.req_id = req_id;
    s_rfid_job.ts = now_ms();
    snprintf(s_rfid_job.phase, sizeof(s_rfid_job.phase), "%.23s", phase ? phase : "");
    snprintf(s_rfid_job.uid, sizeof(s_rfid_job.uid), "%.19s", uid ? uid : "");
    snprintf(s_rfid_job.name, sizeof(s_rfid_job.name), "%.31s", name ? name : "");
    snprintf(s_rfid_job.message, sizeof(s_rfid_job.message), "%.95s", message ? message : "");
    s_rfid_job.done = done;
    s_rfid_job.ok   = ok;
    xSemaphoreGive(s_cloud_mutex);
    s_state_dirty = true;
}

void cloud_firebase_request_clear_logs(void)
{
    s_clear_logs_req = true;
}

void cloud_firebase_request_wifi_reconnect(void)
{
    s_wifi_reconnect_req = true;
}

bool cloud_firebase_get_wifi_status(char *ip_out, size_t ip_len)
{
    if (ip_out && ip_len > 0) {
        ip_out[0] = '\0';
        if (s_cloud_mutex) {
            xSemaphoreTake(s_cloud_mutex, portMAX_DELAY);
            snprintf(ip_out, ip_len, "%s", s_ip_str);
            xSemaphoreGive(s_cloud_mutex);
        }
    }
    return s_sta_connected;
}
