#include "dfplayer.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "DFPLAYER";
#define DFPLAYER_UART UART_NUM_2
#define BUF_SIZE      256

static bool s_ready = false;
static SemaphoreHandle_t s_df_mutex = NULL;

static void dfplayer_send_cmd_unlocked(uint8_t cmd, uint16_t param)
{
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
    vTaskDelay(pdMS_TO_TICKS(100)); /* Tránh mất lệnh khi gửi liên tiếp trên các bản clone */
}

static void dfplayer_send_cmd(uint8_t cmd, uint16_t param)
{
    if (!s_ready) return;
    if (s_df_mutex) xSemaphoreTake(s_df_mutex, portMAX_DELAY);
    dfplayer_send_cmd_unlocked(cmd, param);
    if (s_df_mutex) xSemaphoreGive(s_df_mutex);
}

esp_err_t dfplayer_init(gpio_num_t rx_pin, gpio_num_t tx_pin)
{
    if (!s_df_mutex) {
        s_df_mutex = xSemaphoreCreateMutex();
    }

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

    /* Đúng chân theo tham số truyền vào: ESP32 TX=tx_pin (IO5) -> U3.RX, ESP32 RX=rx_pin (IO4) <- U3.TX */
    err = uart_set_pin(DFPLAYER_UART, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    s_ready = true;
    /* Chờ DFPlayer Mini khởi động ổn định nguồn & đọc thẻ MicroSD */
    vTaskDelay(pdMS_TO_TICKS(1000));
    dfplayer_send_cmd(0x09U, 0x0002U); /* Chọn nguồn phát: TF/MicroSD */
    vTaskDelay(pdMS_TO_TICKS(200));
    dfplayer_set_volume(25);

    const int files = dfplayer_query_file_count();
    if (files >= 0) {
        ESP_LOGI(TAG, "DFPlayer Mini initialized on UART2 (RX=GPIO%d, TX=GPIO%d, SD files=%d)",
                 rx_pin, tx_pin, files);
    } else {
        ESP_LOGI(TAG, "DFPlayer Mini initialized on UART2 (RX=GPIO%d, TX=GPIO%d, no SD query reply)",
                 rx_pin, tx_pin);
    }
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
    /* CMD 0x12: Phát file theo số thứ tự trong thư mục /mp3/0001.mp3..9999.mp3 */
    dfplayer_send_cmd(0x12U, track_number);
}

void dfplayer_play_track(uint16_t track_number)
{
    if (track_number == 0U) return;
    /* CMD 0x03: Phát bài theo thứ tự file trên thẻ SD */
    dfplayer_send_cmd(0x03U, track_number);
}

void dfplayer_play_folder(uint8_t folder, uint8_t track)
{
    if (folder == 0U || track == 0U) return;
    dfplayer_send_cmd(0x0FU, (uint16_t)(((uint16_t)folder << 8U) | track));
}

void dfplayer_next(void)
{
    dfplayer_send_cmd(0x01U, 0x0000U);
}

void dfplayer_prev(void)
{
    dfplayer_send_cmd(0x02U, 0x0000U);
}

void dfplayer_pause(void)
{
    dfplayer_send_cmd(0x0EU, 0x0000U);
}

void dfplayer_resume(void)
{
    dfplayer_send_cmd(0x0DU, 0x0000U);
}

void dfplayer_stop(void)
{
    dfplayer_send_cmd(0x16U, 0x0000U);
}

int dfplayer_query_file_count(void)
{
    if (!s_ready) return -1;
    int result = -1;
    if (s_df_mutex) xSemaphoreTake(s_df_mutex, portMAX_DELAY);
    uart_flush_input(DFPLAYER_UART);
    dfplayer_send_cmd_unlocked(0x48U, 0x0000U);
    uint8_t rx[32];
    int n = uart_read_bytes(DFPLAYER_UART, rx, sizeof(rx), pdMS_TO_TICKS(500));
    for (int i = 0; i + 10 <= n; i++) {
        if (rx[i] == 0x7EU && rx[i + 3] == 0x48U && rx[i + 9] == 0xEFU) {
            result = (int)(((uint16_t)rx[i + 5] << 8U) | rx[i + 6]);
            break;
        }
    }
    if (s_df_mutex) xSemaphoreGive(s_df_mutex);
    return result;
}
