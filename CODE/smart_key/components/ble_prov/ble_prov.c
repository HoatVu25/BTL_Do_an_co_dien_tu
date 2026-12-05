#include "ble_prov.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"


static const char *TAG = "BLE_PROV";

#define BLE_DEVICE_NAME   "SmartDoor-S3"
#define RX_BUF_SIZE       256
#define PIN_MAX_FAILS     5
#define PIN_LOCK_MS       30000

/* UUID (little-endian) cho NimBLE.
 * Service : 5d1c0001-8f6a-4b7e-9c3a-5e11d00d0001
 * RX      : 5d1c0002-...   (write)
 * Status  : 5d1c0003-...   (read + notify)
 */
#define UUID_BYTES(n) \
    0x01, 0x00, 0x0d, 0xd0, 0x11, 0x5e, 0x3a, 0x9c, 0x7e, 0x4b, 0x6a, 0x8f, (n), 0x00, 0x1c, 0x5d

static const ble_uuid128_t UUID_SVC    = BLE_UUID128_INIT(UUID_BYTES(0x01));
static const ble_uuid128_t UUID_RX     = BLE_UUID128_INIT(UUID_BYTES(0x02));
static const ble_uuid128_t UUID_STATUS = BLE_UUID128_INIT(UUID_BYTES(0x03));

static uint8_t  s_own_addr_type;
static uint16_t s_conn_handle   = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_status_handle = 0;
static bool     s_notify_on     = false;
static volatile bool s_wifi_pending = false;
static ble_prov_apply_cb_t s_apply_cb = NULL;
static ble_prov_state_cb_t s_state_cb = NULL;

static volatile bool s_enabled  = false;   /* dang trong cua so cho phep BLE  */
static volatile bool s_radio_up = false;   /* nimble da khoi tao              */
static volatile bool s_synced   = false;   /* host da dong bo (co the adv)    */
static volatile bool s_enabling = false;
static esp_timer_handle_t s_window_timer = NULL;

static char   s_status[24] = "READY";
static char   s_rx[RX_BUF_SIZE];
static size_t s_rx_len      = 0;
static bool   s_rx_overflow = false;

static int     s_pin_fails     = 0;
static int64_t s_pin_lock_till = 0;

static void start_advertising(void);
static void arm_window(int sec);

/* ------------------------------------------------------------------ */

static void set_status(const char *msg)
{
    snprintf(s_status, sizeof(s_status), "%s", msg);
    ESP_LOGI(TAG, "status -> %s", s_status);

    if (s_conn_handle != BLE_HS_CONN_HANDLE_NONE && s_notify_on && s_status_handle) {
        struct os_mbuf *om = ble_hs_mbuf_from_flat(s_status, strlen(s_status));
        if (om) {
            ble_gatts_notify_custom(s_conn_handle, s_status_handle, om);
        }
    }
}

static void handle_message(const char *json)
{
    int64_t now = esp_timer_get_time() / 1000LL;
    if (now < s_pin_lock_till) {
        set_status("ERR:LOCK");
        return;
    }

    cJSON *doc = cJSON_Parse(json);
    if (!doc) {
        set_status("ERR:FMT");
        return;
    }

    const cJSON *ssid = cJSON_GetObjectItem(doc, "ssid");
    const cJSON *pass = cJSON_GetObjectItem(doc, "pass");
    const cJSON *pin  = cJSON_GetObjectItem(doc, "pin");

    size_t ssid_len = cJSON_IsString(ssid) ? strlen(ssid->valuestring) : 0;
    size_t pass_len = cJSON_IsString(pass) ? strlen(pass->valuestring) : 0;
    if (!cJSON_IsString(pin) || ssid_len < 1 || ssid_len > 32 || pass_len > 64 ||
        (pass_len > 0 && pass_len < 8) || !s_apply_cb) {
        set_status("ERR:FMT");
        cJSON_Delete(doc);
        return;
    }

    s_wifi_pending = true;
    ble_prov_result_t res = s_apply_cb(ssid->valuestring,
                                       cJSON_IsString(pass) ? pass->valuestring : "",
                                       pin->valuestring);
    cJSON_Delete(doc);

    if (res == BLE_PROV_BAD_PIN) {
        s_wifi_pending = false;
        if (++s_pin_fails >= PIN_MAX_FAILS) {
            s_pin_fails = 0;
            s_pin_lock_till = now + PIN_LOCK_MS;
            set_status("ERR:LOCK");
        } else {
            set_status("ERR:PIN");
        }
        return;
    }
    s_pin_fails = 0;
    set_status("SAVED");
}

static void rx_feed(const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        char c = (char)data[i];
        if (c == '\n') {
            if (s_rx_overflow) {
                set_status("ERR:FMT");
            } else {
                s_rx[s_rx_len] = '\0';
                handle_message(s_rx);
            }
            s_rx_len = 0;
            s_rx_overflow = false;
        } else if (c == '\r') {
            continue;
        } else if (s_rx_len < RX_BUF_SIZE - 1) {
            s_rx[s_rx_len++] = c;
        } else {
            s_rx_overflow = true;
        }
    }
}

/* ------------------------------------------------------------------ */

static int gatt_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_handle; (void)attr_handle; (void)arg;

    if (ble_uuid_cmp(ctxt->chr->uuid, &UUID_RX.u) == 0 && ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t buf[256];
        uint16_t len = 0;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf), &len) != 0) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        rx_feed(buf, len);
        return 0;
    }

    if (ble_uuid_cmp(ctxt->chr->uuid, &UUID_STATUS.u) == 0 && ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        return os_mbuf_append(ctxt->om, s_status, strlen(s_status)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def s_gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &UUID_SVC.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid      = &UUID_RX.u,
                .access_cb = gatt_access_cb,
                .flags     = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
            },
            {
                .uuid       = &UUID_STATUS.u,
                .access_cb  = gatt_access_cb,
                .val_handle = &s_status_handle,
                .flags      = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
            },
            { 0 },
        },
    },
    { 0 },
};

/* ------------------------------------------------------------------ */

static int gap_event_cb(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            s_conn_handle = event->connect.conn_handle;
            s_rx_len = 0;
            s_rx_overflow = false;
            arm_window(BLE_PROV_WINDOW_SEC); /* co nguoi dang cau hinh -> gia han */
            ESP_LOGI(TAG, "BLE client connected");
        } else if (s_enabled) {
            start_advertising();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
        s_notify_on = false;
        ESP_LOGI(TAG, "BLE client disconnected");
        if (s_enabled) start_advertising();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == s_status_handle) {
            s_notify_on = event->subscribe.cur_notify;
        }
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (s_enabled) start_advertising();
        break;
    default:
        break;
    }
    return 0;
}

static void start_advertising(void)
{
    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.uuids128 = (ble_uuid128_t *)&UUID_SVC;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
    if (ble_gap_adv_set_fields(&fields) != 0) {
        ESP_LOGE(TAG, "adv_set_fields failed");
        return;
    }

    struct ble_hs_adv_fields rsp;
    memset(&rsp, 0, sizeof(rsp));
    rsp.name = (uint8_t *)BLE_DEVICE_NAME;
    rsp.name_len = strlen(BLE_DEVICE_NAME);
    rsp.name_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp);

    struct ble_gap_adv_params params;
    memset(&params, 0, sizeof(params));
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    int rc = ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event_cb, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "adv_start failed rc=%d", rc);
    }
}

static void on_sync(void)
{
    if (ble_hs_id_infer_auto(0, &s_own_addr_type) != 0) {
        ESP_LOGE(TAG, "infer address failed");
        return;
    }
    s_synced = true;
    if (s_enabled) {
        start_advertising();
        ESP_LOGI(TAG, "BLE advertising: %s", BLE_DEVICE_NAME);
    }
}

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static bool radio_init_once(void)
{
    if (s_radio_up) return true;

    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init failed: %s (BLE tat)", esp_err_to_name(err));
        return false;
    }

    ble_hs_cfg.sync_cb = on_sync;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set(BLE_DEVICE_NAME);

    if (ble_gatts_count_cfg(s_gatt_svcs) != 0 || ble_gatts_add_svcs(s_gatt_svcs) != 0) {
        ESP_LOGE(TAG, "GATT service registration failed");
        return false;
    }

    nimble_port_freertos_init(host_task);
    s_radio_up = true;
    return true;
}

/* ------------------------------------------------------------------ */

static void arm_window(int sec)
{
    if (!s_window_timer) return;
    esp_timer_stop(s_window_timer);
    esp_timer_start_once(s_window_timer, (uint64_t)sec * 1000000ULL);
}

static void window_timeout_cb(void *arg)
{
    (void)arg;
    ESP_LOGI(TAG, "Het thoi gian cho phep BLE -> tat");
    ble_prov_disable();
}

static void enable_task(void *arg)
{
    (void)arg;
    if (radio_init_once()) {
        s_enabled = true;
        arm_window(BLE_PROV_WINDOW_SEC);
        if (s_synced) {
            start_advertising();
            ESP_LOGI(TAG, "BLE advertising: %s (%d s)", BLE_DEVICE_NAME, BLE_PROV_WINDOW_SEC);
        }
        snprintf(s_status, sizeof(s_status), "READY");
        if (s_state_cb) s_state_cb(true);
    }
    s_enabling = false;
    vTaskDelete(NULL);
}

void ble_prov_enable(void)
{
    if (s_enabled) {           /* dang bat: chi gia han */
        arm_window(BLE_PROV_WINDOW_SEC);
        return;
    }
    if (s_enabling) return;
    s_enabling = true;
    /* Khoi tao BLE ton stack lon -> chay trong task rieng, khong chiem task ban phim */
    if (xTaskCreate(enable_task, "ble_enable", 6144, NULL, 4, NULL) != pdPASS) {
        s_enabling = false;
    }
}

void ble_prov_disable(void)
{
    if (!s_enabled) return;
    s_enabled = false;
    s_wifi_pending = false;
    if (s_window_timer) esp_timer_stop(s_window_timer);
    if (s_radio_up) {
        ble_gap_adv_stop();
        if (s_conn_handle != BLE_HS_CONN_HANDLE_NONE) {
            ble_gap_terminate(s_conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        }
    }
    ESP_LOGI(TAG, "BLE da tat");
    if (s_state_cb) s_state_cb(false);
}

void ble_prov_start(ble_prov_apply_cb_t apply_cb, ble_prov_state_cb_t state_cb)
{
    s_apply_cb = apply_cb;
    s_state_cb = state_cb;
    if (!s_window_timer) {
        const esp_timer_create_args_t args = { .callback = window_timeout_cb, .name = "ble_window" };
        esp_timer_create(&args, &s_window_timer);
    }
    ESP_LOGI(TAG, "BLE dang TAT. Giu phim # 3 giay de bat.");
}

void ble_prov_notify_wifi_connected(const char *ip)
{
    if (!s_wifi_pending) return;
    s_wifi_pending = false;
    char msg[24];
    snprintf(msg, sizeof(msg), "OK:%s", ip ? ip : "");
    set_status(msg);
    if (s_enabled) arm_window(8); /* cho web kip nhan ket qua roi tu tat */
}

void ble_prov_notify_wifi_failed(int reason)
{
    /* 8 = ASSOC_LEAVE: do chinh ta ngat de ket noi lai, khong phai loi that */
    if (!s_wifi_pending || reason == 8) return;
    char msg[24];
    snprintf(msg, sizeof(msg), "FAIL:%d", reason);
    set_status(msg);
}
