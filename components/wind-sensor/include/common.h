#ifndef WIND_SENSOR_COMMON_H
#define WIND_SENSOR_COMMON_H

#include <time.h>

#include "freertos/FreeRTOS.h"

typedef struct {
    uint8_t frequency;
    time_t  timestamp;
    SemaphoreHandle_t semaphore;
} wind_sensor_t;

#endif
