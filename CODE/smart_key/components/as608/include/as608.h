#ifndef AS608_H
#define AS608_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*as608_progress_cb_t)(const char *message, bool done, bool ok, void *ctx);

esp_err_t as608_init(gpio_num_t rx_pin, gpio_num_t tx_pin);
bool as608_is_ready(void);

/* Quét nhanh không chặn lâu:
 * - finger_present = false nếu chưa có ngón tay đặt lên kính cảm biến
 * - Trả về true nếu khớp mẫu trong Flash AS608 và ghi ID vào *finger_id
 */
bool as608_poll_identify(uint16_t *finger_id, bool *finger_present);

/* Đăng ký mẫu vân tay mới (2 bước) vào ID 1..162 */
bool as608_enroll(uint16_t id, as608_progress_cb_t cb, void *ctx);

/* Xóa mẫu vân tay theo ID trong Flash AS608 */
bool as608_delete_model(uint16_t id);

/* Xóa toàn bộ thư viện vân tay trong Flash AS608 */
bool as608_empty_database(void);

#ifdef __cplusplus
}
#endif

#endif // AS608_H
