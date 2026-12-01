#include "rc522.h"
#include <string.h>
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "RC522";
static spi_device_handle_t spi_dev = NULL;
static bool s_rc522_ready = false;

static esp_err_t rc522_write_reg(uint8_t addr, uint8_t val)
{
    const uint8_t tx[] = {(uint8_t)((addr << 1U) & 0x7EU), val};
    spi_transaction_t t = {
        .length = sizeof(tx) * 8,
        .tx_buffer = tx,
    };
    return spi_device_transmit(spi_dev, &t);
}

static esp_err_t rc522_read_reg(uint8_t addr, uint8_t *val)
{
    const uint8_t tx[] = {(uint8_t)(((addr << 1U) & 0x7EU) | 0x80U), 0};
    uint8_t rx[2] = {0};
    spi_transaction_t t = {
        .length = sizeof(tx) * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    esp_err_t err = spi_device_transmit(spi_dev, &t);
    if (err == ESP_OK)
    {
        *val = rx[1];
    }
    return err;
}

esp_err_t rc522_init(gpio_num_t cs_pin, gpio_num_t mosi_pin, gpio_num_t sck_pin, gpio_num_t miso_pin, gpio_num_t rst_pin)
{
    gpio_config_t rst_cfg = {
        .pin_bit_mask = 1ULL << rst_pin,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&rst_cfg);
    if (err != ESP_OK)
        return err;

    gpio_set_level(rst_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(rst_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    const spi_bus_config_t bus_cfg = {
        .mosi_io_num = mosi_pin,
        .miso_io_num = miso_pin,
        .sclk_io_num = sck_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 16,
    };
    err = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_DISABLED);
    if (err != ESP_OK)
        return err;

    const spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = cs_pin,
        .queue_size = 1,
    };
    err = spi_bus_add_device(SPI2_HOST, &dev_cfg, &spi_dev);
    if (err != ESP_OK)
        return err;

    uint8_t version = 0;
    err = rc522_read_reg(0x37U, &version);
    if (err != ESP_OK || version == 0x00U || version == 0xFFU)
    {
        ESP_LOGE(TAG, "RC522 search failed, version: 0x%02X", version);
        return ESP_ERR_NOT_FOUND;
    }

    rc522_write_reg(0x12U, 0x00U); // TxModeReg: 106 kbps, CRC off
    rc522_write_reg(0x13U, 0x00U); // RxModeReg: 106 kbps, CRC off
    rc522_write_reg(0x24U, 0x26U); // ModWidthReg
    rc522_write_reg(0x2AU, 0x8DU);
    rc522_write_reg(0x2BU, 0x3EU);
    rc522_write_reg(0x2DU, 0x1EU);
    rc522_write_reg(0x2CU, 0x00U);
    rc522_write_reg(0x15U, 0x40U);
    rc522_write_reg(0x11U, 0x3DU);

    uint8_t tx_ctrl = 0;
    if (rc522_read_reg(0x14U, &tx_ctrl) == ESP_OK)
    {
        rc522_write_reg(0x14U, tx_ctrl | 0x03U);
    }

    s_rc522_ready = true;
    ESP_LOGI(TAG, "RC522 initialized (version: 0x%02X)", version);
    return ESP_OK;
}

bool rc522_is_ready(void)
{
    return s_rc522_ready;
}

static esp_err_t rc522_communicate(uint8_t cmd, const uint8_t *tx_data, size_t tx_len,
                                   uint8_t bit_framing,
                                   uint8_t *rx_data, size_t rx_cap, size_t *rx_len)
{
    *rx_len = 0;
    rc522_write_reg(0x01U, 0x00U); // Idle
    rc522_write_reg(0x04U, 0x7FU); // Clear all ComIrqReg flags
    rc522_write_reg(0x0AU, 0x80U); // Flush FIFO

    for (size_t i = 0; i < tx_len; i++)
    {
        rc522_write_reg(0x09U, tx_data[i]);
    }
    rc522_write_reg(0x0DU, bit_framing);
    rc522_write_reg(0x01U, cmd);
    if (cmd == 0x0CU)
    {
        rc522_write_reg(0x0DU, (uint8_t)(bit_framing | 0x80U)); // StartSend + keep TxLastBits
    }

    uint8_t irq = 0;
    for (int poll = 0; poll < 300; poll++)
    {
        if (rc522_read_reg(0x04U, &irq) != ESP_OK || (irq & 0x31U) != 0)
        {
            break;
        }
        esp_rom_delay_us(100);
    }
    rc522_write_reg(0x0DU, bit_framing); // Clear StartSend

    if ((irq & 0x30U) == 0)
        return ESP_ERR_NOT_FOUND;

    uint8_t err_reg = 0;
    if (rc522_read_reg(0x06U, &err_reg) != ESP_OK || (err_reg & 0x1BU) != 0)
    {
        return ESP_ERR_INVALID_RESPONSE;
    }

    uint8_t fifo_lvl = 0;
    if (rc522_read_reg(0x0AU, &fifo_lvl) != ESP_OK)
    {
        return ESP_ERR_INVALID_SIZE;
    }
    fifo_lvl &= 0x7FU;
    if (fifo_lvl > rx_cap)
    {
        return ESP_ERR_INVALID_SIZE;
    }

    for (size_t i = 0; i < fifo_lvl; i++)
    {
        rc522_read_reg(0x09U, &rx_data[i]);
    }
    *rx_len = fifo_lvl;
    return ESP_OK;
}

bool rc522_read_uid(uint8_t uid[4])
{
    const uint8_t req[] = {0x26U};
    const uint8_t anticoll[] = {0x93U, 0x20U};
    uint8_t rx[5];
    size_t rx_len = 0;

    if (rc522_communicate(0x0CU, req, sizeof(req), 0x07U, rx, sizeof(rx), &rx_len) != ESP_OK ||
        rx_len != 2)
    {
        return false;
    }

    rc522_write_reg(0x0EU, 0x00U); // Clear ValuesAfterColl before anticollision
    if (rc522_communicate(0x0CU, anticoll, sizeof(anticoll), 0x00U, rx, sizeof(rx), &rx_len) != ESP_OK ||
        rx_len != sizeof(rx))
    {
        return false;
    }

    if ((uint8_t)(rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4])
    {
        return false;
    }

    memcpy(uid, rx, 4);
    return true;
}
