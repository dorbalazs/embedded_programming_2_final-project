#include <stdint.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

BaseType_t wind_sensor_get_data(uint8_t *speed, time_t *timestamp);
BaseType_t wind_sensor_init(void);
void wind_sensor_deinit(void);
