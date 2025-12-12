#ifndef LINEAR_INTERPOL
#define LINEAR_INTERPOL

#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"

#include <stdint.h>
#include <stdbool.h>

#define NVS_KEY_X0 "lix0_%d"
#define NVS_KEY_X1 "lix1_%d"
#define NVS_KEY_Y0 "liy0_%d"
#define NVS_KEY_Y1 "liy1_%d"

#define FLASH_KEY_BUFFER_SIZE 10

#define INNER_TEMPERATURE_MIN CONFIG_INNER_TEMPERATURE_MIN
#define INNER_TEMPERATURE_MAX CONFIG_INNER_TEMPERATURE_MAX
#define OUTER_TEMPERATURE_MIN CONFIG_OUTER_TEMPERATURE_MIN
#define OUTER_TEMPERATURE_MAX CONFIG_OUTER_TEMPERATURE_MAX

#define NVS_GET_PARAM(KEY, CHANNEL, DEST) do {                                                      \
                                            snprintf(buffer, FLASH_KEY_BUFFER_SIZE, KEY, CHANNEL);  \
                                            if (nvs_get_u16(handle, buffer, &DEST) != ESP_OK) {     \
                                                goto key_error_handler;                             \
                                            }                                                       \
                                          } while(0)

#define NVS_SET_PARAM(KEY, CHANNEL, VAL) do {                                                       \
                                            snprintf(buffer, FLASH_KEY_BUFFER_SIZE, KEY, CHANNEL);  \
                                            if (nvs_set_u16(handle, buffer, (VAL)) != ESP_OK) {     \
                                                goto key_error_handler;                             \
                                            }                                                       \
                                          } while(0)

#define LINEAR_INTERPOLATION_GET_DEFAULT() { .x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .m  = 0, .valid = false }

typedef struct {
    int16_t x0;
    int16_t x1;
    float y0;
    float y1;
    float m;
    bool valid;
} linear_interpol_t;

bool linear_interpolation_validate( linear_interpol_t *li, uint8_t channel );

bool linear_interpolpolation_update(
                                    linear_interpol_t *li,
                                    int16_t x0,
                                    int16_t x1,
                                    float y0,
                                    float y1,
                                    float m,
                                    uint8_t channel
                                    );

BaseType_t linear_interpolation_calibrate(
            linear_interpol_t *li,
            uint8_t idx,
            int16_t x,
            float y,
            uint8_t channel
        );

float linear_interpolation_interpolate( linear_interpol_t *li, uint32_t value );

BaseType_t linear_interpolation_dump_to_nvs( linear_interpol_t *li, uint8_t channel);

BaseType_t linear_interpolation_from_nvs( linear_interpol_t *li, uint8_t channel );

#endif // LINEAR_INTERPOL
