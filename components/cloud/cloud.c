/*
 * SPDX-FileCopyrightText: 2025-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* MQTT Mutual Authentication Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <inttypes.h>

#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "mqtt_client.h"

#include "lwip/err.h"
#include "lwip/sys.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"

#include "cloud.h"
#include "sampling.h"

#define FIRMWARE_VERSION      CONFIG_FIRMWARE_VERSION
#define READINGS_PER_MESSAGE  50
#define MESSAGE_SIZE          5120    /* 50 readings take less than 4 KB */
#define EXTRA_MQTT            256
#define OUTBOX_LIMIT          32768   /* Messages waiting for the reply of AWS */
#define SENDING_PRIORITY      5
#define NETWORK_RECONNECT_TIMEOUT_MS 1000

static const char *TAG = "cloud_component";

static esp_mqtt_client_handle_t client;
static volatile bool connected = false;
static bool mqtt_started = false;

extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_key_pem_start[] asm("_binary_client_key_start");
extern const uint8_t server_cert_pem_start[] asm("_binary_root_ca_pem_start");

static void log_error_if_nonzero(const char *message, int error_code)
{
    if (error_code != 0) {
        ESP_LOGE(TAG, "Last error %s: 0x%x", message, error_code);
    }
}

/*
 * @brief Event handler registered to receive MQTT events
 *
 *  This function is called by the MQTT client event loop.
 *
 * @param handler_args user data registered to the event.
 * @param base Event base for the handler(always MQTT Base in this example).
 * @param event_id The id for the received event.
 * @param event_data The data for the event, esp_mqtt_event_handle_t.
 */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        connected = true;
        sampling_enable_logging();   /* Start the readings, now that they can be sent */
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        connected = false;
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");

        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            log_error_if_nonzero("reported from esp-tls", event->error_handle->esp_tls_last_esp_err);
            log_error_if_nonzero("reported from tls stack", event->error_handle->esp_tls_stack_err);
            log_error_if_nonzero("captured as transport's socket errno",  event->error_handle->esp_transport_sock_errno);
            ESP_LOGI(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));
        }

        break;

    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;
    }
}

static void mqtt_init(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = "mqtts://" CONFIG_AWS_ENDPOINT ":8883",        
        .broker.verification.certificate = (const char *)server_cert_pem_start,
        .credentials = {
            .client_id = CONFIG_AWS_THING_NAME,            
            .authentication = {
                .certificate = (const char *)client_cert_pem_start,
                .key = (const char *)client_key_pem_start,
            },
        },
        .network.reconnect_timeout_ms = NETWORK_RECONNECT_TIMEOUT_MS,
        .buffer.out_size = MESSAGE_SIZE + EXTRA_MQTT,
        .outbox.limit = OUTBOX_LIMIT
    };
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    client = esp_mqtt_client_init(&mqtt_cfg);
    /* The last argument may be used to pass data to the event handler, in this example mqtt_event_handler */
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
}

/********************************* WIFI ****************************/

static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi disconnected, trying again");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        /* Start MQTT only the first time. After that, it reconnects by itself */
        if (!mqtt_started) {
            mqtt_started = true;
            esp_mqtt_client_start(client);
        }
    }
}

void wifi_init_sta(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = CONFIG_WIFI_SSID,
            .password = CONFIG_WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,   /* Don't join a router weaker than WPA2 */
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start() );
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));   /* Wi-Fi does not sleep, so messages go faster */

    ESP_LOGI(TAG, "wifi_init_sta finished.");
}

/********************************* Cloud ****************************/

/* Every reading is either sent to AWS, or removed because the queue was full.
   So this should always be 0. If not, some readings are lost without knowing. */
static int32_t lost_readings(uint32_t last_serial, uint32_t sent, uint32_t removed)
{
    return (int32_t)(last_serial - sent - removed);
}

/* Takes 50 readings from the queue and sends them in one message */
static void sending_task(void *arg)
{
    static char msg[MESSAGE_SIZE];
    reading_t r;
    uint32_t sent = 0;

    while (1) {
        /* A. Without AWS, the readings stay in the queue */
        while (!connected) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }

        /* B. Take 50 readings and write them as text */
        int len = snprintf(msg, sizeof(msg), "{\"version\":\"" FIRMWARE_VERSION "\",\"readings\":[");
        for (int i = 0; i < READINGS_PER_MESSAGE; i++) {
            sampling_get(&r);
            len += snprintf(msg + len, sizeof(msg) - len, "%s[%" PRIu32 ",%" PRId64, i ? "," : "", r.serial, r.time_us);
            if (r.missed) {
                len += snprintf(msg + len, sizeof(msg) - len, ",\"---\"]");
            } else {
                len += snprintf(msg + len, sizeof(msg) - len, ",%d,%d,%d,%d,%d,%d,%d]",
                                r.value[0], r.value[1], r.value[2],
                                r.value[3], r.value[4], r.value[5], 
                                r.value[6]);
            }
        }

        /* C. Check that every reading is counted, and add the result to the message */
        sent += READINGS_PER_MESSAGE;
        uint32_t removed = sampling_removed();
        int32_t lost = lost_readings(r.serial, sent, removed);
        len += snprintf(msg + len, sizeof(msg) - len, "],\"removed\":%" PRIu32 ",\"lost\":%" PRId32 "}", removed, lost);

        /* D. Give it to MQTT. If its space is full, try the same message again */
        while (esp_mqtt_client_publish(client, CONFIG_AWS_THING_NAME "/imu", msg, len, 1, 0) < 0) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }

        /* E. One line in the log every second */
        if (sent % 500 == 0) {
            ESP_LOGI(TAG, "last serial %" PRIu32 ", sent %" PRIu32 ", removed %" PRIu32 ", lost %" PRId32 ", free memory %" PRIu32,
                     r.serial, sent, removed, lost, esp_get_free_heap_size());
        }
    }
}

void cloud_start(void)
{
    /* Initialize NVS, the Wi-Fi driver needs it */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    mqtt_init();
    wifi_init_sta();

    BaseType_t ok = xTaskCreatePinnedToCore(sending_task, "sending", 4096, NULL, SENDING_PRIORITY, NULL, 0);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
