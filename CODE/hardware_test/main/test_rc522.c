#include "test_common.h"
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static spi_device_handle_t s_spi = NULL;

static esp_err_t rc522_wr(uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = { (uint8_t)((reg << 1U) & 0x7EU), val };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx };
    return spi_device_transmit(s_spi, &t);
}

static esp_err_t rc522_rd(uint8_t reg, uint8_t *val)
{
    uint8_t tx[2] = { (uint8_t)(((reg << 1U) & 0x7EU) | 0x80U), 0 };
    uint8_t rx[2] = { 0 };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx, .rx_buffer = rx };
    esp_err_t err = spi_device_transmit(s_spi, &t);
    if (err == ESP_OK && val) *val = rx[1];
    return err;
}

static esp_err_t ensure_rc522_spi(uint8_t *out_ver)
{
    if (!s_spi) {
        gpio_config_t rst = {
            .pin_bit_mask = (1ULL << TEST_RFID_RST_GPIO),
            .mode = GPIO_MODE_OUTPUT,
        };
        gpio_config(&rst);
        gpio_set_level(TEST_RFID_RST_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(TEST_RFID_RST_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(50));

        const spi_bus_config_t bus = {
            .mosi_io_num = TEST_RFID_MOSI_GPIO,
            .miso_io_num = TEST_RFID_MISO_GPIO,
            .sclk_io_num = TEST_RFID_SCK_GPIO,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = 16,
        };
        esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

        const spi_device_interface_config_t dev = {
            .clock_speed_hz = 1000000,
            .mode = 0,
            .spics_io_num = TEST_RFID_CS_GPIO,
            .queue_size = 1,
        };
        err = spi_bus_add_device(SPI2_HOST, &dev, &s_spi);
        if (err != ESP_OK) return err;
    }

    uint8_t ver = 0;
    if (rc522_rd(0x37U, &ver) != ESP_OK) return ESP_FAIL;
    if (out_ver) *out_ver = ver;
    if (ver == 0x00U || ver == 0xFFU) return ESP_ERR_NOT_FOUND;

    rc522_wr(0x12U, 0x00U); /* TxModeReg: 106 kbps, CRC off */
    rc522_wr(0x13U, 0x00U); /* RxModeReg: 106 kbps, CRC off */
    rc522_wr(0x24U, 0x26U); /* ModWidthReg */
    rc522_wr(0x2AU, 0x8DU);
    rc522_wr(0x2BU, 0x3EU);
    rc522_wr(0x2DU, 0x1EU);
    rc522_wr(0x2CU, 0x00U);
    rc522_wr(0x15U, 0x40U);
    rc522_wr(0x11U, 0x3DU);
    uint8_t tx_ctrl = 0;
    if (rc522_rd(0x14U, &tx_ctrl) == ESP_OK) rc522_wr(0x14U, tx_ctrl | 0x03U);
    return ESP_OK;
}

bool quick_check_rc522(uint8_t *version)
{
    return ensure_rc522_spi(version) == ESP_OK;
}

static bool rc522_comm(uint8_t cmd, const uint8_t *tx, size_t tx_len, uint8_t bit_framing,
                       uint8_t *rx, size_t rx_cap, size_t *rx_len)
{
    *rx_len = 0;
    rc522_wr(0x01U, 0x00U); /* Idle */
    rc522_wr(0x04U, 0x7FU); /* Clear all ComIrqReg flags */
    rc522_wr(0x0AU, 0x80U); /* Flush FIFO */
    for (size_t i = 0; i < tx_len; i++) rc522_wr(0x09U, tx[i]);
    rc522_wr(0x0DU, bit_framing);
    rc522_wr(0x01U, cmd);
    if (cmd == 0x0CU) rc522_wr(0x0DU, (uint8_t)(bit_framing | 0x80U)); /* StartSend + keep TxLastBits */

    uint8_t irq = 0;
    for (int i = 0; i < 300; i++) {
        if (rc522_rd(0x04U, &irq) != ESP_OK || (irq & 0x31U) != 0) break;
        esp_rom_delay_us(100);
    }
    rc522_wr(0x0DU, bit_framing); /* Clear StartSend */
    if ((irq & 0x30U) == 0) return false;

    uint8_t err = 0;
    if (rc522_rd(0x06U, &err) != ESP_OK || (err & 0x1BU) != 0) return false;

    uint8_t lvl = 0;
    if (rc522_rd(0x0AU, &lvl) != ESP_OK) return false;
    lvl &= 0x7FU;
    if (lvl > rx_cap) return false;
    for (size_t i = 0; i < lvl; i++) rc522_rd(0x09U, &rx[i]);
    *rx_len = lvl;
    return true;
}

static bool rc522_read_uid4(uint8_t uid[4])
{
    const uint8_t req[1]      = { 0x26U };
    const uint8_t anticoll[2] = { 0x93U, 0x20U };
    uint8_t rx[5];
    size_t len = 0;

    if (!rc522_comm(0x0CU, req, 1, 0x07U, rx, sizeof(rx), &len) || len != 2) return false;

    rc522_wr(0x0EU, 0x00U); /* Clear ValuesAfterColl */
    if (!rc522_comm(0x0CU, anticoll, 2, 0x00U, rx, sizeof(rx), &len) || len != 5) return false;

    if ((uint8_t)(rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4]) return false;
    memcpy(uid, rx, 4);
    return true;
}

void run_test_rc522(void)
{
    printf("\n================ [4] TEST DAU DOC RFID RC522 ================\n");
    printf("Pin PCB (J3): CS=IO%d, MOSI=IO%d, SCK=IO%d, MISO=IO%d, RST=IO%d (3.3V)\n",
           TEST_RFID_CS_GPIO, TEST_RFID_MOSI_GPIO, TEST_RFID_SCK_GPIO,
           TEST_RFID_MISO_GPIO, TEST_RFID_RST_GPIO);

    uint8_t ver = 0;
    if (ensure_rc522_spi(&ver) != ESP_OK) {
        printf("[RC522] LOI: Khong giao tiep duoc MFRC522 (VersionReg = 0x%02X)!\n", ver);
        printf("        Kiem tra: Nguon 3.3V tai J3.1, GND tai J3.3, va 5 day SPI.\n");
        return;
    }

    printf("[RC522] OK! Chip MFRC522 VersionReg = 0x%02X (%s)\n",
           ver, (ver == 0x92U) ? "v2.0" : (ver == 0x91U ? "v1.0" : "Compatible"));
    printf("        Dua the tu S50 / moc khoa NFC vao gan dau doc... Nhan [q] de thoat.\n");

    uint8_t prev[4] = {0};
    bool prev_valid = false;

    while (true) {
        int ch = console_read_char_nonblock();
        if (ch == 'q' || ch == 'Q') {
            printf("[RC522] Thoat test RFID.\n");
            return;
        }

        uint8_t uid[4];
        if (rc522_read_uid4(uid)) {
            if (!prev_valid || memcmp(uid, prev, 4) != 0) {
                memcpy(prev, uid, 4);
                prev_valid = true;
                printf("[RC522] Phat hien the! UID = %02X:%02X:%02X:%02X\n",
                       uid[0], uid[1], uid[2], uid[3]);
            }
        } else {
            prev_valid = false;
        }

        vTaskDelay(pdMS_TO_TICKS(150));
    }
}
