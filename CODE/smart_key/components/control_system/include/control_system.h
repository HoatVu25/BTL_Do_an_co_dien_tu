#ifndef CONTROL_SYSTEM_H
#define CONTROL_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LOCK_CTRL_GPIO          GPIO_NUM_6
#define LOCK_ACTIVE_LEVEL       1

#define LCD_SDA_GPIO            GPIO_NUM_8
#define LCD_SCL_GPIO            GPIO_NUM_9
#define LCD_I2C_ADDR            0x27

#define RFID_CS_GPIO            GPIO_NUM_10
#define RFID_MOSI_GPIO          GPIO_NUM_11
#define RFID_SCK_GPIO           GPIO_NUM_12
#define RFID_MISO_GPIO          GPIO_NUM_13
#define RFID_RST_GPIO           GPIO_NUM_14

#define AS608_RX_GPIO           GPIO_NUM_17
#define AS608_TX_GPIO           GPIO_NUM_18

#define DFPLAYER_RX_GPIO        GPIO_NUM_4
#define DFPLAYER_TX_GPIO        GPIO_NUM_5

#define MAX_RFID_CARDS          20U
#define MAX_FP_USERS            32U
#define PIN_MIN_LEN             4
#define PIN_MAX_LEN             8

#define SEC_MODE_SINGLE         1
#define SEC_MODE_DUAL_FP_PIN    2
#define SEC_MODE_DUAL_RFID_PIN  3
#define SEC_MODE_DUAL_FP_RFID   4

typedef void (*action_t)(void);

typedef enum {
    IDLE_EVENT,
    SYSTEM_READY_EVENT,       /* he thong khoi dong xong, san sang             */
    DOOR_LOCKED_EVENT,        /* chot khoa da dong lai sau khi mo              */
    VERIFY_PASSWORD_EVENT,    /* yeu cau nhap mat khau xac thuc truoc A/B/C/D  */
    RFID_EVENT,               /* the hop le                                    */
    ADD_RFID_EVENT,           /* phim B: yeu cau them the                      */
    DELETE_RFID_EVENT,        /* phim C: yeu cau xoa the                       */
    KEYPAD_EVENT,             /* phim so / xoa ky tu / huy                     */
    CHANGE_PASSWORD_EVENT,    /* phim A: yeu cau doi mat khau                  */
    ADD_FINGERPRINT_EVENT,    /* phim D: yeu cau them van tay                  */
    FINGERPRINT_EVENT,        /* van tay hop le                                */
    VERIFY_DONE_EVENT,        /* mat khau dung                                 */
    VERIFY_FAIL_EVENT,        /* mat khau / the / van tay sai hoac loi         */
    ADD_RFID_DONE_EVENT,      /* them the thanh cong                           */
    DELETE_RFID_DONE_EVENT,   /* xoa the thanh cong                            */
    FINGERPRINT_STEP2_EVENT,  /* nhac dat ngon tay lan 2 khi dang ky           */
    FINGERPRINT_DONE_EVENT,   /* dang ky van tay thanh cong                    */
    DUPLICATE_EVENT,          /* mat khau / the / van tay da ton tai           */
    CARD_NOT_FOUND_EVENT,     /* xoa the nhung the khong ton tai               */
    INVALID_PASSWORD_EVENT,   /* mat khau moi khong du 4..8 chu so             */
    CHANGE_PASSWORD_DONE_EVENT,
    DUAL_STEP2_PIN_EVENT,     /* 2FA: lop 1 OK, yeu cau nhap mat khau lop 2    */
    DUAL_STEP2_FP_EVENT,      /* 2FA: lop 1 OK, yeu cau dat van tay lop 2      */
    DUAL_STEP2_RFID_EVENT,    /* 2FA: lop 1 OK, yeu cau quet the lop 2         */
    LOCKOUT_EVENT,            /* sai qua so lan cho phep -> tam khoa 30s       */
    REMOTE_UNLOCK_EVENT,      /* mo khoa tu xa tu Web Vercel / Firebase        */
    PLAY_MANUAL_TRACK_EVENT,  /* phat track am thanh thu nghiem tu Web         */
    BLE_PAIRING_EVENT,        /* giu phim # 3s: bat BLE cap Wi-Fi              */
    WIFI_STATUS_EVENT,        /* giu phim * 3s: kiem tra ket noi Wi-Fi         */
    SYSTEM_RESET_EVENT        /* giu phim 0 3s: khoi dong lai ESP32            */
} system_event_t;

typedef enum {
    IDLE_STATE,
    VERIFY_STATE,
    VERIFY_PASSWORD_STATE,
    CHANGE_PASSWORD_STATE,
    ADD_FINGERPRINT_STATE,
    ADD_RFID_STATE,
    DELETE_RFID_STATE,
    RFID_LEARN_STATE,
} system_state_t;

typedef struct {
    system_state_t current_state;
    system_event_t event;
    action_t       action;
    system_state_t next_state;
} system_fsm_t;

typedef struct {
    int  security_mode;         /* 1..4 */
    int  dual_timeout_sec;      /* 5..60 */
    char password[PIN_MAX_LEN + 1];
    int  unlock_duration_sec;   /* 1..10 (gioi han an toan LY-03) */
    int  max_wrong_attempts;    /* 3..10 */
    bool audio_enabled;
    int  audio_volume;          /* 0..30 */
    char wifi_ssid[33];
    char wifi_pass[65];
    char firebase_url[160];
    char firebase_auth[80];
} sys_config_t;

typedef struct {
    uint8_t uid[4];
    char    name[32];
    char    added_at[20];
} rfid_card_t;

typedef struct {
    uint16_t id;
    char     name[32];
    char     added_at[20];
} fp_user_t;

typedef struct {
    sys_config_t config;
    rfid_card_t  rfid_cards[MAX_RFID_CARDS];
    uint8_t      rfid_count;
    fp_user_t    fp_users[MAX_FP_USERS];
    uint8_t      fp_count;

    bool         door_unlocked;
    uint32_t     unlock_remaining_ms;
    uint32_t     lockout_remaining_ms;
    int          wrong_attempts;
    bool         dual_active;
    char         dual_prompt[16];
    uint32_t     dual_remaining_ms;
    bool         rfid_learn_active;
    bool         fp_enroll_active;

    char         lcd1[17];
    char         lcd2[17];
    bool         hw_lcd;
    bool         hw_rc522;
    bool         hw_as608;
    bool         hw_dfplayer;
    bool         hw_keypad;
} sys_runtime_snapshot_t;

extern volatile system_state_t current_state;
extern QueueHandle_t system_queue;
extern QueueHandle_t lcd_queue;
extern QueueHandle_t dfplayer_queue;

esp_err_t control_system_init(void);
void control_system_run(void);

void control_system_lock_set(bool open);
bool control_system_is_locked_out(void);
bool control_system_is_audio_enabled(void);
uint8_t control_system_get_audio_volume(void);

bool control_system_check_password(const char *pin);
bool control_system_change_password(const char *pin);
bool control_system_check_rfid(const uint8_t uid[4]);
int  control_system_add_rfid(const uint8_t uid[4]);
int  control_system_add_rfid_named(const uint8_t uid[4], const char *name);
int  control_system_add_rfid_str(const char *uid_str, const char *name);
int  control_system_delete_rfid(const uint8_t uid[4]);
int  control_system_delete_rfid_str(const char *uid_str);

void control_system_on_fp_enrolled(uint16_t id, const char *name);
void control_system_on_fp_deleted(uint16_t id);

/* Cac ham dieu khien tu Cloud Firebase */
void control_system_remote_unlock(void);
void control_system_force_lock(void);
bool control_system_start_rfid_scan_add(double req_id, const char *name);
void control_system_cancel_remote_mode(void);
bool control_system_request_fp_enroll(double req_id, uint16_t id, const char *name);
bool control_system_request_fp_delete(uint16_t id);
void control_system_apply_config(const sys_config_t *cfg, bool update_wifi, bool update_firebase);
void control_system_get_config(sys_config_t *out);
void control_system_get_snapshot(sys_runtime_snapshot_t *out);
void control_system_format_time(char *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif // CONTROL_SYSTEM_H
