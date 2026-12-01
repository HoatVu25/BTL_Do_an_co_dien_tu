#ifndef APP_STATE_H
#define APP_STATE_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define MAX_RFID_CARDS      32
#define MAX_FP_USERS        64
#define MAX_LOG_ENTRIES     40

#define SEC_MODE_SINGLE         1
#define SEC_MODE_DUAL_FP_PIN    2
#define SEC_MODE_DUAL_RFID_PIN  3
#define SEC_MODE_DUAL_FP_RFID   4

typedef struct {
    int  security_mode;         /* 1..4 */
    int  dual_timeout_sec;      /* 5..60 */
    char pin_code[12];          /* 4..8 digits */
    int  unlock_duration_sec;   /* 1..10 (LY-03 safety limit) */
    int  max_wrong_attempts;    /* 3..10 */
    bool audio_enabled;
    int  audio_volume;          /* 0..30 */
    char wifi_ssid[33];
    char wifi_pass[65];
    char firebase_url[160];     /* URL Firebase Realtime Database */
    char firebase_auth[80];     /* Database Secret / Auth token (tùy chọn) */
} app_config_t;

typedef struct {
    char uid[24];
    char name[40];
    char added_at[24];
} rfid_entry_t;

typedef struct {
    uint16_t id;
    char     name[40];
    char     added_at[24];
} fp_entry_t;

typedef struct {
    char time[24];
    char method[16];
    char user[64];
    bool valid;
} log_entry_t;

typedef struct {
    bool lcd;
    bool rc522;
    bool as608;
    bool dfplayer;
    bool keypad;
} hw_health_t;

typedef struct {
    SemaphoreHandle_t mutex;

    app_config_t config;
    rfid_entry_t rfid_list[MAX_RFID_CARDS];
    size_t       rfid_count;

    fp_entry_t   fp_list[MAX_FP_USERS];
    size_t       fp_count;

    log_entry_t  logs[MAX_LOG_ENTRIES];
    size_t       log_count;

    hw_health_t  hw;

    /* Trạng thái vận hành thực thời */
    bool         door_unlocked;
    int64_t      unlock_until_ms;
    int64_t      lockout_until_ms;
    int          wrong_attempts;

    bool         dual_active;
    char         dual_first_method[16];
    char         dual_user[48];
    char         dual_prompt[24];
    int64_t      dual_until_ms;

    char         lcd1[20];
    char         lcd2[20];

    bool         rfid_learn_mode;
    int64_t      rfid_learn_until_ms;

    /* Yêu cầu đăng ký vân tay từ WebSocket / Cloud -> Main task thực thi */
    bool         fp_enroll_pending;
    bool         fp_enroll_active;
    uint16_t     fp_enroll_id;
    char         fp_enroll_name[40];

    /* Thời gian tạm chặn nhận diện mở khóa sau khi vừa đăng ký vân tay / quét học thẻ */
    int64_t      suppress_auth_until_ms;

    /* Yêu cầu lưu lại Wi-Fi STA */
    bool         wifi_reconnect_pending;

    /* Thông tin mạng */
    char         ip_str[20];
    char         wifi_mode_str[16];
    bool         sta_connected;
} app_state_t;

extern app_state_t g_state;

/* Tiện ích thời gian (ms từ lúc khởi động & chuỗi thời gian thực/uptime) */
int64_t app_now_ms(void);
void app_format_time(char *buf, size_t len);

/* Lưu / nạp dữ liệu bền vững trong NVS */
void storage_init(void);
void storage_load_all(void);
void storage_save_config(void);
void storage_save_rfid(void);
void storage_save_fp(void);
void storage_save_logs(void);

/* Các hành động điều khiển lõi được gọi từ cả main loop lẫn WebSocket */
void smart_door_set_lock(bool unlock, bool play_lock_sound);
void smart_door_update_lcd(const char *line1, const char *line2);
void smart_door_flash_lcd(const char *line1, const char *line2, uint32_t duration_ms);
void smart_door_play_audio(uint16_t track);
void smart_door_record_access(const char *method, const char *user, bool valid,
                              const char *lcd1, const char *lcd2);
void smart_door_verify_access(const char *method, const char *user, bool valid,
                              const char *lcd1, const char *lcd2);

#endif /* APP_STATE_H */
