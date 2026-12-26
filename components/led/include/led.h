#pragma once

/* Sets up the LED pin and its hardware timer. Call it from core 1. */
void led_init(void);

/* Starts the timer. After this, the LED blinks by itself. */
void led_start(void);