idf_component_register(SRCS "sampling.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_gptimer esp_timer imu)