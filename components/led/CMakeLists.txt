idf_component_register(SRCS "led.c"
                       PRIV_REQUIRES esp_driver_gptimer esp_driver_gpio
                       INCLUDE_DIRS "include")
