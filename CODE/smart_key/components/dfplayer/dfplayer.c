#include "dfplayer.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "DFPLAYER";
#define DFPLAYER_UART UART_NUM_2
#define BUF_SIZE      256

static bool s_ready = false;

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
}

esp_err_t dfplayer_init(gpio_num_t rx_pin, gpio_num_t tx_pin)
{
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
    /* Chờ DFPlayer Mini khởi động ổn định nguồn & đọc thẻ TF/SD */
    vTaskDelay(pdMS_TO_TICKS(500));
    dfplayer_send_cmd(0x09U, 0x0002U); /* Chọn nguồn phát: TF/MicroSD */
    vTaskDelay(pdMS_TO_TICKS(150));
    dfplayer_set_volume(22);

    ESP_LOGI(TAG, "DFPlayer Mini initialized on UART2 (RX=%d, TX=%d)", rx_pin, tx_pin);
    return ESP_OK;
}

bool dfplayer_is_ready(void)
{
    return s_ready;
}

void dfplayer_set_volume(uint8_t volume)
{
    if (volume > 30) volume = 30;
    dfplayer_send_cmd(0x06U, volume);
}

void dfplayer_play_mp3(uint16_t track_number)
{
    if (track_number == 0) return;
    /* CMD 0x12: Phát file theo số thứ tự trong thư mục /mp3/0001.mp3..9999.mp3 */
    dfplayer_send_cmd(0x12U, track_number);
}

void dfplayer_play_track(uint16_t track_number)
{
    dfplayer_play_mp3(track_number);
}

void dfplayer_stop(void)
{
    dfplayer_send_cmd(0x16U, 0x0000U);
}
