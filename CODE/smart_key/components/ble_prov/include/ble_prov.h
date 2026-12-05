#ifndef BLE_PROV_H
#define BLE_PROV_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Cap Wi-Fi (SSID + password) qua BLE (NimBLE GATT server).
 *
 * BLE mac dinh TAT. Giu phim # tren ban phim 3 giay de bat (tu tat sau 2 phut).
 * Khi bat, thiet bi quang ba BLE ten "SmartDoor-S3". Client (Web Bluetooth tren Vercel)
 * ghi tung manh (<= 20 byte) vao RX characteristic, ket thuc bang '\n':
 *     {"ssid":"...","pass":"...","pin":"<ma PIN cua>"}\n
 * ESP kiem tra PIN -> luu NVS -> ket noi lai Wi-Fi STA, bao ket qua qua
 * Status characteristic (notify):
 *     READY | SAVED | OK:<ip> | FAIL:<ly do> | ERR:PIN | ERR:FMT | ERR:LOCK
 */
typedef enum { BLE_PROV_OK = 0, BLE_PROV_BAD_PIN = 1 } ble_prov_result_t;

/* Callback do ung dung cung cap: kiem tra PIN, luu Wi-Fi + ket noi lai */
typedef ble_prov_result_t (*ble_prov_apply_cb_t)(const char *ssid, const char *pass, const char *pin);

/* Callback bao BLE bat/tat (de hien thi LCD) */
typedef void (*ble_prov_state_cb_t)(bool active);

/* Dang ky callback. KHONG bat BLE: BLE chi quang ba sau khi goi ble_prov_enable() */
void ble_prov_start(ble_prov_apply_cb_t apply_cb, ble_prov_state_cb_t state_cb);

/* Bat BLE (quang ba) trong BLE_PROV_WINDOW_SEC giay. Goi lai de gia han.
 * An toan khi goi tu bat ky task nao (vd: task ban phim khi giu phim #). */
void ble_prov_enable(void);

/* Tat quang ba + ngat ket noi BLE */
void ble_prov_disable(void);

#define BLE_PROV_WINDOW_SEC 120

/* Duoc cloud_firebase goi khi Wi-Fi STA co IP / bi ngat (de bao ve BLE) */
void ble_prov_notify_wifi_connected(const char *ip);
void ble_prov_notify_wifi_failed(int reason);

#ifdef __cplusplus
}
#endif

#endif // BLE_PROV_H
