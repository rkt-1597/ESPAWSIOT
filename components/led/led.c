#include <stdio.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "sdkconfig.h"
#include "led.h"
#include "driver/gptimer.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define LED_QUEUE_LENGTH 50       /* 5 seconds, since the LED changes 10 times per second */

static QueueHandle_t led_queue = NULL;

static const char *TAG = "led_component";

#define LED_GPIO         CONFIG_BLINK_GPIO
#define LED_INTERVAL_US  (CONFIG_LED_INTERVAL_MS * 1000)   /* 100 ms = 5 Hz, 500 ms = 1 Hz */
#define LED_START_US     1000     /* LED timer is 1 ms ahead of the sampling timer */


static gptimer_handle_t led_timer = NULL;
static int led_state = 0;

static void configure_led(void)
{
    ESP_LOGI(TAG, "Example configured to blink GPIO LED %d!", LED_GPIO);
    gpio_reset_pin(LED_GPIO);
    /* Set the GPIO as a push/pull output */
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_GPIO, led_state);   /* LED is OFF at the start */
}

static bool IRAM_ATTR led_timer_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_data)
{
    led_state = !led_state;
    gpio_set_level(LED_GPIO, led_state);    

    /* For the web page. If the queue is full, this change is not added */
    BaseType_t high_task_awoken = pdFALSE;
    led_change_t change = { .time_us = esp_timer_get_time(), .state = led_state };
    xQueueSendFromISR(led_queue, &change, &high_task_awoken);
    return (high_task_awoken == pdTRUE);
}

void led_init(void)
{
    // Configure GPIO for LED
    configure_led();

    led_queue = xQueueCreate(LED_QUEUE_LENGTH, sizeof(led_change_t));
    ESP_ERROR_CHECK(led_queue ? ESP_OK : ESP_ERR_NO_MEM);

    // Configure timer
    gptimer_config_t timer_config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, // 1MHz, 1 tick=1us
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&timer_config, &led_timer));

    // Register the callback for every timer interrupt
    gptimer_event_callbacks_t cbs = {
        .on_alarm = led_timer_cb,
    };
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(led_timer, &cbs, NULL));

    gptimer_alarm_config_t alarm_config = {
        .reload_count = 0,
        .alarm_count = LED_INTERVAL_US, // 100 ms or 500 ms
        .flags.auto_reload_on_alarm = true,
    };
    ESP_ERROR_CHECK(gptimer_set_alarm_action(led_timer, &alarm_config));

    ESP_ERROR_CHECK(gptimer_set_raw_count(led_timer, LED_START_US));

    ESP_LOGI(TAG, "Enable timer");
    ESP_ERROR_CHECK(gptimer_enable(led_timer));}

void led_start(void)
{
    ESP_ERROR_CHECK(gptimer_start(led_timer));
}

void led_get(led_change_t *change)
{
    xQueueReceive(led_queue, change, portMAX_DELAY);
}