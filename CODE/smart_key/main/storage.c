#include "app_state.h"
#include "board_pins.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "STORAGE";
#define NVS_NS "smartdoor"

app_state_t g_state;

int64_t app_now_ms(void)
{
    return esp_timer_get_time() / 1000LL;
}

void app_format_time(char *buf, size_t len)
{
    time_t now = 0;
    struct tm ti;
    time(&now);
    localtime_r(&now, &ti);
    if (ti.tm_year + 1900 >= 2024) {
        strftime(buf, len, "%d/%m/%Y %H:%M:%S", &ti);
    } else {
        uint32_t sec = (uint32_t)(app_now_ms() / 1000LL);
        snprintf(buf, len, "Up %02lu:%02lu:%02lu",
                 (unsigned long)(sec / 3600U),
                 (unsigned long)((sec % 3600U) / 60U),
                 (unsigned long)(sec % 60U));
    }
}

static void load_defaults(void)
{
    memset(&g_state.config, 0, sizeof(g_state.config));
    g_state.config.security_mode       = SEC_MODE_SINGLE;
    g_state.config.dual_timeout_sec    = 15;
    strncpy(g_state.config.pin_code, "123456", sizeof(g_state.config.pin_code) - 1);
    g_state.config.unlock_duration_sec = 3; /* LY-03 12VDC: 3s mặc định, tối đa 10s */
    g_state.config.max_wrong_attempts  = 5;
    g_state.config.audio_enabled       = true;
    g_state.config.audio_volume        = 25;
    strncpy(g_state.config.wifi_ssid, DEFAULT_STA_SSID, sizeof(g_state.config.wifi_ssid) - 1);
    strncpy(g_state.config.wifi_pass, DEFAULT_STA_PASS, sizeof(g_state.config.wifi_pass) - 1);
    strncpy(g_state.config.firebase_url, DEFAULT_FIREBASE_URL, sizeof(g_state.config.firebase_url) - 1);
    strncpy(g_state.config.firebase_auth, DEFAULT_FIREBASE_AUTH, sizeof(g_state.config.firebase_auth) - 1);

    /* Mẫu mặc định ban đầu để dễ kiểm thử */
    g_state.rfid_count = 1;
    strncpy(g_state.rfid_list[0].uid, "DE:AD:BE:EF", sizeof(g_state.rfid_list[0].uid) - 1);
    strncpy(g_state.rfid_list[0].name, "The quan tri mau", sizeof(g_state.rfid_list[0].name) - 1);
    strncpy(g_state.rfid_list[0].added_at, "Mac dinh", sizeof(g_state.rfid_list[0].added_at) - 1);

    g_state.fp_count = 1;
    g_state.fp_list[0].id = 1;
    strncpy(g_state.fp_list[0].name, "Quan tri vien #1", sizeof(g_state.fp_list[0].name) - 1);
    strncpy(g_state.fp_list[0].added_at, "Mac dinh", sizeof(g_state.fp_list[0].added_at) - 1);

    g_state.log_count = 0;
    strncpy(g_state.lcd1, " SMART DOOR S3  ", sizeof(g_state.lcd1) - 1);
    strncpy(g_state.lcd2, "TRANG THAI: KHOA", sizeof(g_state.lcd2) - 1);
    strncpy(g_state.ip_str, "192.168.4.1", sizeof(g_state.ip_str) - 1);
    strncpy(g_state.wifi_mode_str, "SoftAP", sizeof(g_state.wifi_mode_str) - 1);
}

void storage_init(void)
{
    g_state.mutex = xSemaphoreCreateRecursiveMutex();
    load_defaults();

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void save_blob(const char *key, const void *data, size_t len)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, key, data, len);
    nvs_commit(h);
    nvs_close(h);
}

static bool load_blob(const char *key, void *dst, size_t max_len, size_t *out_len)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t req = max_len;
    esp_err_t err = nvs_get_blob(h, key, dst, &req);
    nvs_close(h);
    if (err == ESP_OK && out_len) *out_len = req;
    return err == ESP_OK;
}

void storage_load_all(void)
{
    size_t len = 0;
    app_config_t cfg_tmp;
    if (load_blob("cfg", &cfg_tmp, sizeof(cfg_tmp), &len) && len == sizeof(cfg_tmp)) {
        g_state.config = cfg_tmp;
        /* Nếu NVS cũ chưa có Wi-Fi / Firebase URL thì tự động điền giá trị mặc định */
        if (g_state.config.wifi_ssid[0] == '\0' && DEFAULT_STA_SSID[0] != '\0') {
            strncpy(g_state.config.wifi_ssid, DEFAULT_STA_SSID, sizeof(g_state.config.wifi_ssid) - 1);
            strncpy(g_state.config.wifi_pass, DEFAULT_STA_PASS, sizeof(g_state.config.wifi_pass) - 1);
        }
        if (g_state.config.firebase_url[0] == '\0' && DEFAULT_FIREBASE_URL[0] != '\0') {
            strncpy(g_state.config.firebase_url, DEFAULT_FIREBASE_URL, sizeof(g_state.config.firebase_url) - 1);
        }
        ESP_LOGI(TAG, "Loaded config from NVS (mode=%d, vol=%d, wifi='%s')",
                 g_state.config.security_mode, g_state.config.audio_volume, g_state.config.wifi_ssid);
    }

    if (load_blob("rfid", g_state.rfid_list, sizeof(g_state.rfid_list), &len)) {
        g_state.rfid_count = len / sizeof(rfid_entry_t);
        if (g_state.rfid_count > MAX_RFID_CARDS) g_state.rfid_count = MAX_RFID_CARDS;
        ESP_LOGI(TAG, "Loaded %u RFID cards from NVS", (unsigned)g_state.rfid_count);
    }

    if (load_blob("fp", g_state.fp_list, sizeof(g_state.fp_list), &len)) {
        g_state.fp_count = len / sizeof(fp_entry_t);
        if (g_state.fp_count > MAX_FP_USERS) g_state.fp_count = MAX_FP_USERS;
        ESP_LOGI(TAG, "Loaded %u fingerprints from NVS", (unsigned)g_state.fp_count);
    }

    if (load_blob("logs", g_state.logs, sizeof(g_state.logs), &len)) {
        g_state.log_count = len / sizeof(log_entry_t);
        if (g_state.log_count > MAX_LOG_ENTRIES) g_state.log_count = MAX_LOG_ENTRIES;
        ESP_LOGI(TAG, "Loaded %u access logs from NVS", (unsigned)g_state.log_count);
    }
}

void storage_save_config(void)
{
    save_blob("cfg", &g_state.config, sizeof(g_state.config));
}

void storage_save_rfid(void)
{
    save_blob("rfid", g_state.rfid_list, g_state.rfid_count * sizeof(rfid_entry_t));
}

void storage_save_fp(void)
{
    save_blob("fp", g_state.fp_list, g_state.fp_count * sizeof(fp_entry_t));
}

void storage_save_logs(void)
{
    save_blob("logs", g_state.logs, g_state.log_count * sizeof(log_entry_t));
}
