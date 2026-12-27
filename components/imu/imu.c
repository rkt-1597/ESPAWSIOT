#include <esp_err.h>
#include <esp_log.h>
#include <mpu6050.h>

#include "sdkconfig.h"
#include "imu.h"

static const char *TAG = "imu_component";

/* After a failed reading, the next readings are marked as missed without trying the IMU.
   Otherwise every reading takes around 0.3 seconds, since the I2C library tries 4 times. */
#define SKIP_AFTER_FAILURE  500      /* 500 readings = 1 second */

static int skip = 0;

static mpu6050_dev_t dev;

esp_err_t imu_init(void)
{
    ESP_ERROR_CHECK(i2cdev_init());
    ESP_ERROR_CHECK(mpu6050_init_desc(&dev, MPU6050_I2C_ADDRESS_LOW, 0, CONFIG_IMU_SDA_GPIO, CONFIG_IMU_SCL_GPIO));

    /* The IMU needs some time after power on, so try up to 5 times */
    esp_err_t res = ESP_FAIL;
    for (int i = 0; i < 5 && res != ESP_OK; i++) {
        vTaskDelay(pdMS_TO_TICKS(200));
        res = i2c_dev_probe(&dev.i2c_dev, I2C_DEV_WRITE);
    }
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "IMU not found");
        return res;
    }
    ESP_LOGI(TAG, "Found IMU device");

    ESP_ERROR_CHECK(mpu6050_init(&dev));
    
    /* The IMU makes a new reading 1000 / (1 + 0) = 1000 times per second */
    ESP_ERROR_CHECK(mpu6050_set_rate(&dev, 0));

    /* Low pass filter at 184 Hz. The MPU6500 has a separate register (0x1D) for the
       accelerometer, which the library does not set */

    uint8_t filter = 1;
    ESP_ERROR_CHECK(mpu6050_set_dlpf_mode(&dev, MPU6050_DLPF_1));
    ESP_ERROR_CHECK(i2c_dev_write_reg(&dev.i2c_dev, 0x1D, &filter, 1));

    ESP_LOGI(TAG, "Accel range: %d", dev.ranges.accel);
    ESP_LOGI(TAG, "Gyro range:  %d", dev.ranges.gyro);
    return ESP_OK;
}

esp_err_t imu_read(int16_t value[7])
{
    /* The IMU did not reply some time ago, so do not try it now */
    if (skip > 0) {
        skip--;
        return ESP_FAIL;
    }

    /* All the 14 bytes are read in one transfer (burst read) */
    uint8_t b[14];
    esp_err_t res = i2c_dev_read_reg(&dev.i2c_dev, 0x3B, b, sizeof(b));
    if (res != ESP_OK) {
        skip = SKIP_AFTER_FAILURE;
        return res;
    }

    /* Each value is of 2 bytes, and the higher byte comes first */
    value[0] = (int16_t)((b[0] << 8) | b[1]);      /* Accelerometer X */
    value[1] = (int16_t)((b[2] << 8) | b[3]);      /* Accelerometer Y */
    value[2] = (int16_t)((b[4] << 8) | b[5]);      /* Accelerometer Z */
    value[3] = (int16_t)((b[8] << 8) | b[9]);      /* Gyroscope X */
    value[4] = (int16_t)((b[10] << 8) | b[11]);    /* Gyroscope Y */
    value[5] = (int16_t)((b[12] << 8) | b[13]);    /* Gyroscope Z */
    value[6] = (int16_t)((b[6] << 8) | b[7]);      /* Temperature */
    return ESP_OK;
}