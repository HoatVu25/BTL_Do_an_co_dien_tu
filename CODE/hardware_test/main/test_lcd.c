#include "test_common.h"
#include <stdio.h>
#include <string.h>
#include "driver/i2c_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_bus_handle_t s_bus = NULL;

static esp_err_t ensure_i2c_bus(void)
{
    if (s_bus) return ESP_OK;
    const i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = TEST_LCD_SDA_GPIO,
        .scl_io_num = TEST_LCD_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&bus_cfg, &s_bus);
}

bool quick_check_lcd(uint8_t *found_addr)
{
    if (found_addr) *found_addr = 0;
    if (ensure_i2c_bus() != ESP_OK) return false;

    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        if (i2c_master_probe(s_bus, addr, 50) == ESP_OK) {
            if (found_addr) *found_addr = addr;
            return true;
        }
    }
    return false;
}

static esp_err_t lcd_write_nibble(i2c_master_dev_handle_t dev, uint8_t nibble, bool rs, bool bl)
{
    const uint8_t base = (uint8_t)((nibble & 0xF0U) | (bl ? 0x08U : 0U) | (rs ? 0x01U : 0U));
    const uint8_t seq[3] = { base, (uint8_t)(base | 0x04U), base };
    return i2c_master_transmit(dev, seq, sizeof(seq), 100);
}

static esp_err_t lcd_send(i2c_master_dev_handle_t dev, uint8_t val, bool rs, bool bl)
{
    esp_err_t err = lcd_write_nibble(dev, val & 0xF0U, rs, bl);
    if (err != ESP_OK) return err;
    return lcd_write_nibble(dev, (uint8_t)(val << 4U), rs, bl);
}

static void lcd_print_lines(i2c_master_dev_handle_t dev, const char *l1, const char *l2, bool bl)
{
    const uint8_t addrs[2] = { 0x80U, 0xC0U };
    const char *lines[2]   = { l1, l2 };
    for (int r = 0; r < 2; r++) {
        char buf[17];
        snprintf(buf, sizeof(buf), "%-16.16s", lines[r]);
        lcd_send(dev, addrs[r], false, bl);
        for (int c = 0; c < 16; c++) {
            lcd_send(dev, (uint8_t)buf[c], true, bl);
        }
    }
}

void run_test_lcd(void)
{
    printf("\n================ [2] TEST MAN HINH LCD 1602 I2C ================\n");
    printf("Pin PCB: SDA=GPIO%d, SCL=GPIO%d (J2 LCD, nguon 5V)\n", TEST_LCD_SDA_GPIO, TEST_LCD_SCL_GPIO);

    if (ensure_i2c_bus() != ESP_OK) {
        printf("[LCD] LOI: Khong khoi tao duoc I2C0!\n");
        return;
    }

    printf("[I2C] Dang quet dia chi I2C (0x08..0x77)...\n");
    uint8_t lcd_addr = 0;
    int found_cnt = 0;
    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        if (i2c_master_probe(s_bus, addr, 50) == ESP_OK) {
            printf("  -> Tim thay thiet bi I2C tai dia chi: 0x%02X\n", addr);
            if (lcd_addr == 0) lcd_addr = addr;
            found_cnt++;
        }
    }

    if (found_cnt == 0) {
        printf("[LCD] KHONG TIM THAY thiet bi I2C nao!\n");
        printf("      Kiem tra: Nguon 5V tai J2.2, GND tai J2.1, day SDA(IO8)/SCL(IO9).\n");
        return;
    }

    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = lcd_addr,
        .scl_speed_hz    = 100000,
    };
    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(s_bus, &dev_cfg, &dev) != ESP_OK) {
        printf("[LCD] LOI them thiet bi 0x%02X!\n", lcd_addr);
        return;
    }

    /* Khoi tao 4-bit HD44780 qua PCF8574 (dung esp_rom_delay_us vi FREERTOS_HZ=100) */
    vTaskDelay(pdMS_TO_TICKS(50));
    lcd_write_nibble(dev, 0x30U, false, true); esp_rom_delay_us(5000);
    lcd_write_nibble(dev, 0x30U, false, true); esp_rom_delay_us(200);
    lcd_write_nibble(dev, 0x30U, false, true);
    lcd_write_nibble(dev, 0x20U, false, true);
    lcd_send(dev, 0x28U, false, true);
    lcd_send(dev, 0x0CU, false, true);
    lcd_send(dev, 0x06U, false, true);
    lcd_send(dev, 0x01U, false, true);
    esp_rom_delay_us(2000);

    printf("[LCD] Da khoi tao LCD tai 0x%02X! Hay nhin man hinh & van bien tro tuong phan neu mo.\n", lcd_addr);
    printf("      Nhan [b] bat/tat den nen | Nhan [q] quay lai Menu.\n");

    bool bl = true;
    int sec = 0;
    char l1[32], l2[32];
    snprintf(l1, sizeof(l1), "LCD I2C: 0x%02X OK", lcd_addr);

    while (true) {
        snprintf(l2, sizeof(l2), "Dem giay: %04d s", (sec++) % 10000);
        lcd_print_lines(dev, l1, l2, bl);

        for (int t = 0; t < 20; t++) {
            int ch = console_read_char_nonblock();
            if (ch == 'q' || ch == 'Q') {
                i2c_master_bus_rm_device(dev);
                printf("[LCD] Thoat test LCD.\n");
                return;
            }
            if (ch == 'b' || ch == 'B') {
                bl = !bl;
                printf("[LCD] Den nen: %s\n", bl ? "BAT" : "TAT");
                lcd_print_lines(dev, l1, l2, bl);
            }
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
}
