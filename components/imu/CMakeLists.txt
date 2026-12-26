idf_component_register(SRCS "imu.c"
                      INCLUDE_DIRS "include"
                      PRIV_REQUIRES mpu6050 i2cdev)
