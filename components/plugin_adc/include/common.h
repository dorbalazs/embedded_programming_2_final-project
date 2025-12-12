#ifndef ADC_COMMON_H
#define ADC_COMMON_H

#include <stdint.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "nvs.h"
#include "nvs_flash.h"

#include "running_average.h"
#include "running_hysteresis.h"
#include "linear_interpolation.h"

typedef struct {

    running_average_t running_average;
    running_hyst_t    running_hyst;
    linear_interpol_t linear_interpol;

    time_t last_read_ts;
    float  value;
 
    uint16_t raw;
    uint16_t normalized;

    SemaphoreHandle_t semaphore;

} temperature_channel_params_t;

typedef struct {
    uint32_t conversion;
    uint32_t channel;
    uint32_t timeout;
    uint32_t invalid_data;
    uint32_t no_available_data;
} adc_errors_t;

BaseType_t nvs_ad_namespace_open( nvs_handle_t *handle );

#define ADC_BITS (12)
#define NUMBER_OF_CHANNELS CONFIG_NUMBER_OF_CHANNELS

#endif
