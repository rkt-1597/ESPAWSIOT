#pragma once

#include <stdint.h>

/* One change of the LED */
typedef struct {
    int64_t time_us;     /* Time since startup, in microseconds */
    int32_t state;       /* 1 = ON, 0 = OFF */
} led_change_t;

/* Takes the oldest change from the LED queue. Waits if the queue is empty. */
void led_get(led_change_t *change);

/* Sets up the LED pin and its hardware timer. Call it from core 1. */
void led_init(void);

/* Starts the timer. After this, the LED blinks by itself. */
void led_start(void);