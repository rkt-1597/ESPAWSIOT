#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "cloud.h"
#include "led.h"
#include "sampling.h"
#include "imu.h"
#include "web_page.h"

static const char *TAG = "stage-6-led-status-on-webpage";

void app_main(void)
{

    ESP_LOGI(TAG, "Running on core %d", xPortGetCoreID());
    if (imu_init() != ESP_OK) {
        return;
    }
    led_init();
    sampling_init();
    led_start();
    sampling_start();
    cloud_start();
    web_page_start();
}