#ifndef CLOUD_FIREBASE_H
#define CLOUD_FIREBASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Khoi dong Wi-Fi STA (non-blocking) + SNTP + task dong bo Firebase RTDB */
void cloud_firebase_start(void);

/* Danh dau trang thai da thay doi de day len Firebase ngay */
void cloud_firebase_mark_dirty(void);

/* Day 1 ban ghi log vao hang doi de POST len smartdoor/logs.json */
void cloud_firebase_enqueue_log(const char *method, const char *user, bool valid);

/* Cap nhat tien trinh job dang ky van tay tu xa theo reqId */
void cloud_firebase_set_fp_job(double req_id, const char *phase, uint16_t fp_id,
                               const char *name, const char *message, bool done, bool ok);

/* Cap nhat tien trinh job quet & them the RFID tu xa theo reqId */
void cloud_firebase_set_rfid_job(double req_id, const char *phase, const char *uid,
                                 const char *name, const char *message, bool done, bool ok);

/* Yeu cau xoa toan bo smartdoor/logs.json tren Firebase */
void cloud_firebase_request_clear_logs(void);

/* Yeu cau ap dung lai cau hinh Wi-Fi STA moi tu NVS */
void cloud_firebase_request_wifi_reconnect(void);

/* Lay trang thai ket noi Wi-Fi STA (tra ve true neu da co IP) */
bool cloud_firebase_get_wifi_status(char *ip_out, size_t ip_len);

#ifdef __cplusplus
}
#endif

#endif // CLOUD_FIREBASE_H
