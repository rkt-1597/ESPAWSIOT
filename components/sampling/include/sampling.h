#pragma once

#include <stdint.h>
#include <stdbool.h>

/* One reading. It takes 28 bytes in the queue. */
typedef struct __attribute__((packed, aligned(4))) {
    int64_t time_us;     /* Time since startup, in microseconds */
    uint32_t serial;     /* 1, 2, 3 ... */
    int16_t value[7];    /* Accelerometer X Y Z, temperature, gyroscope X Y Z */
    uint16_t missed;     /* 1 if the IMU did not reply */
} reading_t;

/* Makes the queue, the task and the 2 ms timer. Call it from core 1. */
void sampling_init(void);

/* Starts the timer. After this, readings come in the queue every 2 ms. */
void sampling_start(void);

/* Readings are put in the queue only after this is called. */
void sampling_enable_logging(void);

/* Takes the oldest reading from the queue. Waits if the queue is empty. */
void sampling_get(reading_t *reading);

/* Number of readings removed because the queue was full */
uint32_t sampling_removed(void);

/* true: stop taking readings, false: start again */
void sampling_pause(bool pause);