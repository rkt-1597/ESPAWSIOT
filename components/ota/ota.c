#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"
#include "sdkconfig.h"

#include "ota.h"
#include "sampling.h"

#define OTA_PRIORITY   3        /* Lowest, so that the web page keeps working */
#define BUFFER_SIZE    4096     /* The download link of S3 is long */

static const char *TAG = "ota_component";

static const char *status = "";
static volatile bool running = false;

/* Downloads the file and writes it in the slot which is not in use.
   Returns the result as text, and *done is true if it is successful. */
static const char *download(const char *url, bool *done)
{
    esp_http_client_config_t http_config = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,    /* To verify that it is really AWS */
        .timeout_ms = 10000,
        .buffer_size = BUFFER_SIZE,
        .buffer_size_tx = BUFFER_SIZE,
        .keep_alive_enable = true,
    };
    esp_https_ota_config_t ota_config = {
        .http_config = &http_config,
    };
    esp_https_ota_handle_t handle = NULL;

    /* A. Open the link */
    if (esp_https_ota_begin(&ota_config, &handle) != ESP_OK) {
        return "Update failed: file not available";
    }

    /* B. Download and write, one part at a time */
    esp_err_t err;
    do {
        err = esp_https_ota_perform(handle);
    } while (err == ESP_ERR_HTTPS_OTA_IN_PROGRESS);

    if (err != ESP_OK) {
        esp_https_ota_abort(handle);
        return (err == ESP_FAIL) ? "Update failed: download not completed" : "Update failed: file not valid";
    }

    /* C. Verify the complete file, and select its slot for the next start */
    if (esp_https_ota_finish(handle) != ESP_OK) {
        return "Update failed: file not valid";
    }

    *done = true;
    return "Update done, restarting";
}

/* arg is the download link */
static void ota_task(void *arg)
{
    bool done = false;

    status = "Updating";
    sampling_pause(true);       /* Writing in the flash would disturb the 2 ms timing */

    status = download(arg, &done);
    ESP_LOGI(TAG, "%s", status);

    if (done) {
        vTaskDelay(pdMS_TO_TICKS(1000));    /* Time for the web page to show it */
        esp_restart();
    }

    sampling_pause(false);
    running = false;
    vTaskDelete(NULL);
}

void ota_start(const char *url)
{
    if (running) {
        return;     /* Update button is pressed again during the update */
    }
    running = true;
    if (xTaskCreatePinnedToCore(ota_task, "ota", 8192, (void *)url, OTA_PRIORITY, NULL, 0) != pdPASS) {
        status = "Update failed: not enough memory";
        running = false;
    }
}

const char *ota_status(void)
{
    return status;
}