#ifndef AS608_H
#define AS608_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Khoi tao UART1 (57600 bps) va kiem tra ket noi cam bien van tay AS608 */
esp_err_t as608_init(gpio_num_t rx_pin, gpio_num_t tx_pin);

/* Kiem tra cam bien AS608 da san sang chua */
bool as608_is_ready(void);

/* Kiem tra lai ket noi AS608 qua lenh VfyPwd */
bool as608_check_connection(void);

/* Cho dat ngon tay (present=true) hoac nhac ngon tay (present=false) */
bool as608_wait_finger(bool present, uint32_t timeout_ms);

/* Them/dang ky van tay moi (quet 2 lan) va luu vao finger_id trong Flash AS608 */
bool as608_enroll(uint16_t finger_id);

/* Kiem tra van tay (cho dat tay trong timeout_ms): tra ve true neu khop va ghi ID vao *finger_id */
bool as608_identify(uint16_t *finger_id, uint32_t timeout_ms);

/* Quet van tay khong chan lau cho vong lap chinh (phan biet chua dat tay vs dat tay sai) */
bool as608_poll_identify(uint16_t *finger_id, bool *finger_present);

/* Xoa 1 mau van tay theo ID trong Flash AS608 */
bool as608_delete(uint16_t finger_id);

/* Xoa toan bo mau van tay trong Flash AS608 */
bool as608_empty(void);

/* Doc so luong mau van tay dang luu trong AS608 (-1 neu loi giao tiep) */
int as608_get_count(void);

/* Doc bang chi muc 256-bit (ID 0..255) cac mau van tay dang co trong Flash AS608 */
bool as608_read_index_table(uint8_t bitmap[32]);

/* Dat thong tin dang ky van tay tu xa (Web Vercel / Firebase) */
void as608_set_remote_enroll(double req_id, uint16_t id, const char *name);

/* Yeu cau xoa 1 mau van tay theo ID tu xa */
void as608_request_remote_delete(uint16_t id);

/* Task quet kiem tra va them van tay AS608 */
void fingerprint_task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // AS608_H
