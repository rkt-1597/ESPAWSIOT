#include <stdio.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "cloud.h"
#include "led.h"
#include "sampling.h"

static const char *TAG = "stage-3-hardware-timers";

void app_main(void)
{
    reading_t reading;

    ESP_LOGI(TAG, "Running on core %d", xPortGetCoreID());

    /* Prepare both, and then start both together */
    led_init();
    sampling_init();
    led_start();
    sampling_start();

    cloud_start();
}