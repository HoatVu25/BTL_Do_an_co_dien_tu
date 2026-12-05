#include "esp_log.h"
#include "control_system.h"

static const char *TAG = "smart_key_main";

void app_main(void)
{
    if (control_system_init() != ESP_OK) {
        ESP_LOGE(TAG, "Khoi tao he thong that bai");
        return;
    }

    control_system_run(); /* tao 4 task, app_main ket thuc */
}
