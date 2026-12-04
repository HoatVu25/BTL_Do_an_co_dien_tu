#ifndef CONTROL_SYSTEM_H
#define CONTROL_SYSTEM_H

#include <stdbool.h>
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

typedef void (*action_t)(void);

typedef enum {
    IDLE_EVENT,
    SYSTEM_READY_EVENT,     /* he thong khoi dong xong, san sang             */
    DOOR_LOCKED_EVENT,      /* chot khoa da dong lai sau khi mo              */
    VERIFY_PASSWORD_EVENT,  /* yeu cau nhap mat khau xac thuc truoc A/B/C/D  */
    RFID_EVENT,             /* the hop le                                    */
    ADD_RFID_EVENT,         /* phim B: yeu cau them the                      */
    DELETE_RFID_EVENT,      /* phim C: yeu cau xoa the                       */
    KEYPAD_EVENT,           /* phim so / xoa ky tu / huy                     */
    CHANGE_PASSWORD_EVENT,  /* phim A: yeu cau doi mat khau                  */
    ADD_FINGERPRINT_EVENT,  /* phim D: yeu cau them van tay                  */
    FINGERPRINT_EVENT,      /* van tay hop le                                */
    VERIFY_DONE_EVENT,      /* mat khau dung                                 */
    VERIFY_FAIL_EVENT,      /* mat khau / the / van tay sai hoac loi         */
    ADD_RFID_DONE_EVENT,    /* them the thanh cong                           */
    DELETE_RFID_DONE_EVENT, /* xoa the thanh cong                            */
    FINGERPRINT_STEP2_EVENT,/* nhac dat ngon tay lan 2 khi dang ky           */
    FINGERPRINT_DONE_EVENT, /* dang ky van tay thanh cong                    */
    DUPLICATE_EVENT,        /* mat khau / the / van tay da ton tai           */
    CARD_NOT_FOUND_EVENT,   /* xoa the nhung the khong ton tai               */
    INVALID_PASSWORD_EVENT, /* mat khau moi khong du 4..8 chu so             */
    CHANGE_PASSWORD_DONE_EVENT
} system_event_t;

typedef enum {
    IDLE_STATE,
    VERIFY_STATE,
    VERIFY_PASSWORD_STATE,
    CHANGE_PASSWORD_STATE,
    ADD_FINGERPRINT_STATE,
    ADD_RFID_STATE,
    DELETE_RFID_STATE,
} system_state_t;

typedef struct {
    system_state_t current_state;
    system_event_t event;
    action_t       action;
    system_state_t next_state;
} system_fsm_t;

extern volatile system_state_t current_state;
extern QueueHandle_t system_queue;
extern QueueHandle_t lcd_queue;
extern QueueHandle_t dfplayer_queue;

esp_err_t control_system_init(void);
void control_system_run(void);

void control_system_lock_set(bool open);
bool control_system_check_password(const char *pin);
bool control_system_change_password(const char *pin);
bool control_system_check_rfid(const uint8_t uid[4]);
int  control_system_add_rfid(const uint8_t uid[4]);
int  control_system_delete_rfid(const uint8_t uid[4]);

#ifdef __cplusplus
}
#endif

#endif // CONTROL_SYSTEM_H
