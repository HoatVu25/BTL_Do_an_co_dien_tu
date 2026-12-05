#include "dfplayer.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "control_system.h"

/* So thu tu cac ban ghi tren the SD tuong ung voi tung event */
enum {
    TRACK_UNLOCK_OK       = 1,  /* Mo khoa thanh cong (co san)                   */
    TRACK_ACCESS_DENIED   = 2,  /* Xac thuc sai / that bai (co san)              */
    TRACK_DOOR_LOCKED     = 4,  /* Cua da duoc khoa an toan (co san)             */
    TRACK_SYSTEM_READY    = 7,  /* He thong san sang (co san)                    */
    TRACK_ENROLL_OK       = 8,  /* Them / xoa / doi mat khau thanh cong (co san) */
    TRACK_VERIFY_PASSWORD = 9,  /* Vui long nhap mat khau xac thuc (moi)         */
    TRACK_CHANGE_PASSWORD = 10, /* Vui long nhap mat khau moi (moi)              */
    TRACK_ADD_RFID        = 11, /* Vui long dua the lai gan (moi)                */
    TRACK_DELETE_RFID     = 12, /* Vui long dua the can xoa lai gan (moi)        */
    TRACK_ADD_FINGERPRINT = 13, /* Vui long dat ngon tay len cam bien (moi)      */
    TRACK_DUPLICATE       = 14, /* Thong tin xac thuc da ton tai (moi)           */
    TRACK_FP_STEP2        = 15, /* Vui long dat lai ngon tay lan hai (moi)       */
    TRACK_CARD_NOT_FOUND  = 16, /* The khong ton tai trong he thong (moi)        */
    TRACK_INVALID_PWD     = 17, /* Mat khau phai co tu bon den tam chu so (moi)  */
    TRACK_DELETE_RFID_OK  = 18, /* Da xoa the thanh cong (moi)                   */
    TRACK_DUAL_PIN        = 19, /* Xac thuc buoc 1 thanh cong, vui long nhap MK  */
    TRACK_DUAL_FP         = 20, /* Xac thuc buoc 1 thanh cong, dat van tay       */
    TRACK_DUAL_RFID       = 21, /* Xac thuc buoc 1 thanh cong, quet the          */
    TRACK_LOCKOUT         = 22, /* Nhap sai qua so lan cho phep, tam khoa        */
};

static const char *TAG = "DFPLAYER";
#define DFPLAYER_UART UART_NUM_2
#define BUF_SIZE      256

static bool s_ready = false;
static volatile bool s_vol_dirty = false;
static volatile uint16_t s_manual_track = 0;

/* ==================== TANG GIAO TIEP TRUYEN THONG (UART2) ==================== */

static void dfplayer_send_cmd(uint8_t cmd, uint16_t param)
{
    if (!s_ready) return;

    uint8_t packet[10] = {
        0x7EU, 0xFFU, 0x06U, cmd, 0x00U,
        (uint8_t)(param >> 8U), (uint8_t)(param & 0xFFU),
        0x00U, 0x00U, 0xEFU
    };

    uint16_t sum = 0;
    for (size_t i = 1; i < 7; i++) {
        sum = (uint16_t)(sum + packet[i]);
    }
    uint16_t checksum = (uint16_t)(0U - sum);
    packet[7] = (uint8_t)(checksum >> 8U);
    packet[8] = (uint8_t)(checksum & 0xFFU);

    uart_write_bytes(DFPLAYER_UART, packet, sizeof(packet));
    vTaskDelay(pdMS_TO_TICKS(100)); // Tranh mat lenh khi gui lien tiep tren cac ban clone DFPlayer
}

/* ==================== TANG HAM CHUC NANG HE THONG ==================== */

esp_err_t dfplayer_init(gpio_num_t rx_pin, gpio_num_t tx_pin)
{
    s_ready = false;

    const uart_config_t uart_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_driver_install(DFPLAYER_UART, BUF_SIZE, 0, 0, NULL, 0);
    if (err != ESP_OK) return err;

    err = uart_param_config(DFPLAYER_UART, &uart_config);
    if (err != ESP_OK) return err;

    err = uart_set_pin(DFPLAYER_UART, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    s_ready = true;
    vTaskDelay(pdMS_TO_TICKS(1000)); // Cho DFPlayer khoi dong va doc the TF/MicroSD
    dfplayer_send_cmd(0x09U, 0x0002U); // Chon nguon phat: the TF/SD
    dfplayer_set_volume(30);
    ESP_LOGI(TAG, "DFPlayer initialized on UART2 (RX=%d, TX=%d)", rx_pin, tx_pin);
    return ESP_OK;
}

bool dfplayer_is_ready(void)
{
    return s_ready;
}

void dfplayer_set_volume(uint8_t volume)
{
    if (volume > 30U) volume = 30U;
    dfplayer_send_cmd(0x06U, volume);
}

void dfplayer_play_mp3(uint16_t track_number)
{
    if (track_number == 0U) return;
    dfplayer_send_cmd(0x12U, track_number); // /mp3/0001.mp3..9999.mp3
}

void dfplayer_play_track(uint16_t track_number)
{
    if (track_number == 0U) return;
    ESP_LOGI(TAG, "Play track %u", (unsigned)track_number);
    dfplayer_send_cmd(0x03U, track_number);
}

void dfplayer_play_folder(uint8_t folder, uint8_t track)
{
    if (folder == 0U || track == 0U) return;
    dfplayer_send_cmd(0x0FU, (uint16_t)(((uint16_t)folder << 8U) | track)); // /01/001.mp3
}

void dfplayer_stop(void)
{
    dfplayer_send_cmd(0x16U, 0x0000U);
}

void dfplayer_sync_volume(void)
{
    s_vol_dirty = true;
}

void dfplayer_request_play_track(uint16_t track_number)
{
    if (track_number == 0U || !dfplayer_queue) return;
    s_manual_track = track_number;
    system_event_t evt = PLAY_MANUAL_TRACK_EVENT;
    xQueueSend(dfplayer_queue, &evt, 0);
}

void dfplayer_task(void *arg)
{
    (void)arg;
    system_event_t evt;
    dfplayer_set_volume(control_system_get_audio_volume());

    while (1)
    {
        if (xQueueReceive(dfplayer_queue, &evt, pdMS_TO_TICKS(500)) != pdTRUE) {
            if (s_vol_dirty && dfplayer_is_ready()) {
                s_vol_dirty = false;
                dfplayer_set_volume(control_system_get_audio_volume());
            }
            continue;
        }
        if (!dfplayer_is_ready()) {
            continue;
        }
        if (s_vol_dirty) {
            s_vol_dirty = false;
            dfplayer_set_volume(control_system_get_audio_volume());
        }
        if (evt == PLAY_MANUAL_TRACK_EVENT) {
            uint16_t tr = s_manual_track;
            if (tr > 0U) dfplayer_play_track(tr);
            continue;
        }
        if (!control_system_is_audio_enabled()) {
            continue;
        }

        switch (evt) {
        case SYSTEM_READY_EVENT:
            dfplayer_play_track(TRACK_SYSTEM_READY);
            break;

        case DOOR_LOCKED_EVENT:
            dfplayer_play_track(TRACK_DOOR_LOCKED);
            break;

        case VERIFY_PASSWORD_EVENT:
            dfplayer_play_track(TRACK_VERIFY_PASSWORD);
            break;

        case VERIFY_DONE_EVENT:
        case RFID_EVENT:
        case FINGERPRINT_EVENT:
        case REMOTE_UNLOCK_EVENT:
            dfplayer_play_track(TRACK_UNLOCK_OK);
            break;

        case VERIFY_FAIL_EVENT:
            dfplayer_play_track(TRACK_ACCESS_DENIED);
            break;

        case DUPLICATE_EVENT:
            dfplayer_play_track(TRACK_DUPLICATE);
            break;

        case FINGERPRINT_STEP2_EVENT:
            dfplayer_play_track(TRACK_FP_STEP2);
            break;

        case CARD_NOT_FOUND_EVENT:
            dfplayer_play_track(TRACK_CARD_NOT_FOUND);
            break;

        case INVALID_PASSWORD_EVENT:
            dfplayer_play_track(TRACK_INVALID_PWD);
            break;

        case CHANGE_PASSWORD_EVENT:
            dfplayer_play_track(TRACK_CHANGE_PASSWORD);
            break;

        case ADD_RFID_EVENT:
            dfplayer_play_track(TRACK_ADD_RFID);
            break;

        case DELETE_RFID_EVENT:
            dfplayer_play_track(TRACK_DELETE_RFID);
            break;

        case ADD_FINGERPRINT_EVENT:
            dfplayer_play_track(TRACK_ADD_FINGERPRINT);
            break;

        case ADD_RFID_DONE_EVENT:
        case FINGERPRINT_DONE_EVENT:
        case CHANGE_PASSWORD_DONE_EVENT:
            dfplayer_play_track(TRACK_ENROLL_OK);
            break;

        case DELETE_RFID_DONE_EVENT:
            dfplayer_play_track(TRACK_DELETE_RFID_OK);
            break;

        case DUAL_STEP2_PIN_EVENT:
            dfplayer_play_track(TRACK_DUAL_PIN);
            break;

        case DUAL_STEP2_FP_EVENT:
            dfplayer_play_track(TRACK_DUAL_FP);
            break;

        case DUAL_STEP2_RFID_EVENT:
            dfplayer_play_track(TRACK_DUAL_RFID);
            break;

        case LOCKOUT_EVENT:
            dfplayer_play_track(TRACK_LOCKOUT);
            break;

        default:
            break;
        }
    }
}