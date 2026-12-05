#ifndef KEYPAD4X4_H
#define KEYPAD4X4_H

#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif


#define KEYPAD_COL1_GPIO         GPIO_NUM_16     /* J6.5 */
#define KEYPAD_COL2_GPIO         GPIO_NUM_48     /* J6.6 */
#define KEYPAD_COL3_GPIO         GPIO_NUM_47     /* J6.7 */
#define KEYPAD_COL4_GPIO         GPIO_NUM_42     /* J6.8 */

#define KEYPAD_ROW1_GPIO         GPIO_NUM_41     /* J6.1 */
#define KEYPAD_ROW2_GPIO         GPIO_NUM_40     /* J6.2 */
#define KEYPAD_ROW3_GPIO         GPIO_NUM_39     /* J6.3 */
#define KEYPAD_ROW4_GPIO         GPIO_NUM_38

/* Khoi tao ban phim ma tran 4x4 theo cac chan co dinh o tren */
esp_err_t keypad4x4_init(void);

/* Kiem tra ban phim 4x4 da san sang chua */
bool keypad4x4_is_ready(void);

/* Doc 1 phim nhan ('0'..'9','A'..'D','*','#'), tra ve '\0' neu khong nhan (co chong doi & chong lap) */
char keypad4x4_get_key(void);

/* Phim `key` co dang duoc giu hay khong (quet truc tiep, khong chong lap) */
bool keypad4x4_is_pressed(char key);

/* Task quet ban phim 4x4 */
void keypad_task(void *arg);

#ifdef __cplusplus
}
#endif

#endif // KEYPAD4X4_H
