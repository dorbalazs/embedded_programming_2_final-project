#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <time.h>

BaseType_t plugin_adc_init(void);

void plugin_adc_deinit(void);

BaseType_t plugin_adc_get_normalized( uint8_t channel, uint16_t *ret );

BaseType_t plugin_adc_get_temperature_value( uint8_t channel, float *ret, time_t *ts );
