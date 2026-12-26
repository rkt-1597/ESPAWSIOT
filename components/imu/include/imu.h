esp_err_t imu_init(void);

/* Takes one reading: accelerometer X Y Z, gyroscope X Y Z, temperature */
esp_err_t imu_read(int16_t value[7]);