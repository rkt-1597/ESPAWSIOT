#include <stdio.h>
#include <inttypes.h>
#include <sys/socket.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_http_server.h"
#include "sdkconfig.h"

#include "led.h"
#include "web_page.h"
#include "ota.h"

#define MAX_CLIENTS    4
#define WEB_PRIORITY   5

static httpd_handle_t server = NULL;

extern const char page_start[] asm("_binary_page_html_start");

/* http://<IP address>/ : sends the page */
static esp_err_t page_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, page_start);
}

/* http://<IP address>/ws : the page connects here, and this connection stays open.
   When the Update button is pressed, the page sends 1.1 */
static esp_err_t ws_handler(httpd_req_t *req)
{
    uint8_t buf[32] = { 0 };
    httpd_ws_frame_t frame = { .payload = buf };
    esp_err_t err = httpd_ws_recv_frame(req, &frame, sizeof(buf) - 1);
    if (err == ESP_OK && strcmp((char *)buf, "1.1") == 0) {
        ota_start(CONFIG_OTA_URL_V1_1);
    }
    return err;
}

/* Runs when a phone connects. By default, TCP holds a small message till the phone
   replies to the previous one. This setting sends it immediately. */
static esp_err_t phone_connected(httpd_handle_t hd, int sockfd)
{
    int on = 1;
    setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    return ESP_OK;
}

/* Sends one text to all the phones on which the page is open */
static void send_to_all(char *text, int len)
{
    int sockets[MAX_CLIENTS];
    size_t count = MAX_CLIENTS;

    if (httpd_get_client_list(server, &count, sockets) != ESP_OK) {
        return;
    }
    for (size_t i = 0; i < count; i++) {
        if (httpd_ws_get_fd_info(server, sockets[i]) == HTTPD_WS_CLIENT_WEBSOCKET) {
            httpd_ws_frame_t frame = {
                .type = HTTPD_WS_TYPE_TEXT,
                .payload = (uint8_t *)text,
                .len = len,
            };
            httpd_ws_send_data(server, sockets[i], &frame);
        }
    }
}

/* Waits for a change of the LED, and sends it to the page */
static void web_task(void *arg)
{
    led_change_t change;
    char text[128];

    while (1) {
        led_get(&change);
        int len = snprintf(text, sizeof(text), "%s %s %" PRId64 " %s", CONFIG_FIRMWARE_VERSION,
                           change.state ? "ON" : "OFF", change.time_us, ota_status());
        send_to_all(text, len);
    }
}

void web_page_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.core_id = 0;
    config.max_open_sockets = MAX_CLIENTS;
    config.open_fn = phone_connected;
    config.lru_purge_enable = true;     /* If all are used, close the oldest one */
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    httpd_uri_t page = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = page_handler,
    };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &page));

    httpd_uri_t ws = {
        .uri = "/ws",
        .method = HTTP_GET,
        .handler = ws_handler,
        .is_websocket = true,
    };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &ws));

    BaseType_t ok = xTaskCreatePinnedToCore(web_task, "web", 4096, NULL, WEB_PRIORITY, NULL, 0);
    ESP_ERROR_CHECK(ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}