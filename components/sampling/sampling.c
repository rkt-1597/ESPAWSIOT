#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "esp_attr.h"

#include "sampling.h"
#include "imu.h"

#define SAMPLING_INTERVAL_US  2000    /* 2 ms = 500 Hz */
#define QUEUE_LENGTH          2500    /* 5 seconds x 500 readings */
#define SAMPLING_PRIORITY     20

static gptimer_handle_t sampling_timer = NULL;
static TaskHandle_t sampling_task_handle = NULL;
static QueueHandle_t reading_queue = NULL;
static volatile uint32_t removed = 0;
static volatile bool logging = false;   /* Becomes true when AWS is connected for the first time */
static volatile bool paused = false;    /* true during the OTA update */

/* Runs in an interrupt every 2 ms. It only wakes up the sampling task. */
static bool IRAM_ATTR sampling_timer_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_data)
{
    BaseType_t high_task_awoken = pdFALSE;
    vTaskNotifyGiveFromISR(sampling_task_handle, &high_task_awoken);
    return (high_task_awoken == pdTRUE);   /* Switch to the sampling task immediately */
}

static void add_to_queue(const reading_t *reading)
{
    if (xQueueSend(reading_queue, reading, 0) != pdTRUE) {
        /* Queue is full: remove the oldest reading and count it */
        reading_t oldest;
        if (xQueueReceive(reading_queue, &oldest, 0) == pdTRUE) {
            removed++;
        }
        xQueueSend(reading_queue, reading, 0);
    }
}

static void IRAM_ATTR sampling_task(void *arg)
{
    reading_t reading = { 0 };

    while (1) {
        uint32_t wake_ups = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!logging || paused) {
            continue;   /* AWS is not connected yet, or an update is running */
        }
        reading.serial += wake_ups;

        gpio_set_level(CONFIG_SAMPLE_GPIO, 1);
        reading.time_us = esp_timer_get_time();
        reading.missed = (imu_read(reading.value) != ESP_OK);
        gpio_set_level(CONFIG_SAMPLE_GPIO, 0);

        add_to_queue(&reading);
    }
}

void sampling_init(void)
{
    /* Sample pin */
    gpio_reset_pin(CONFIG_SAMPLE_GPIO);
    gpio_set_direction(CONFIG_SAMPLE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(CONFIG_SAMPLE_GPIO, 0);

    /* Queue, and the task on core 1 */
    reading_queue = xQueueCreate(QUEUE_LENGTH, sizeof(reading_t));
    ESP_ERROR_CHECK(reading_queue ? ESP_OK : ESP_ERR_NO_MEM);
    BaseType_t ok = xTaskCreatePinnedToCore(sampling_task, "sampling", 4096, NULL,
                                            SAMPLING_PRIORITY, &sampling_task_handle, 1);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);

    /* Timer, same as in the LED component */
    gptimer_config_t timer_config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, // 1MHz, 1 tick=1us
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&timer_config, &sampling_timer));

    gptimer_event_callbacks_t cbs = {
        .on_alarm = sampling_timer_cb,
    };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(sampling_timer, &cbs, NULL));

    gptimer_alarm_config_t alarm_config = {
        .reload_count = 0,
        .alarm_count = SAMPLING_INTERVAL_US,
        .flags.auto_reload_on_alarm = true,
    };
    ESP_ERROR_CHECK(gptimer_set_alarm_action(sampling_timer, &alarm_config));
    ESP_ERROR_CHECK(gptimer_enable(sampling_timer));
}

void sampling_start(void)
{
    ESP_ERROR_CHECK(gptimer_start(sampling_timer));
}

void sampling_enable_logging(void)
{
    logging = true;
}

void sampling_get(reading_t *reading)
{
    xQueueReceive(reading_queue, reading, portMAX_DELAY);
}

uint32_t sampling_removed(void)
{
    return removed;
}

void sampling_pause(bool pause)
{
    paused = pause;
}