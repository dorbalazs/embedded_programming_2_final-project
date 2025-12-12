#include <stdint.h>
#include <inttypes.h>

#include "esp_log.h"

#include "common.h"
#include "running_hysteresis.h"

static const char *TAG = "RUNNING_HYSTERESIS";

void running_hysteresis_init( running_hyst_t *rh, uint32_t data ) {

    if (!rh) return;

    rh->min  = data - HYSTERESIS/2;
    rh->max  = data + HYSTERESIS/2;
    rh->hyst = HYSTERESIS;
}

uint32_t running_hysteresis_update( running_hyst_t *rh, uint32_t value ) {

    if (!rh) return 0;

    if ( value < rh->min ) {
        rh->min = (uint32_t)MAX(0, (int)(value - rh->hyst));
        rh->max = rh->min+rh->hyst;
        return rh->min;
    }

    if ( value > rh->max ) {
        rh->max = (uint32_t)MIN((1<<ADC_BITS), (value+rh->hyst));
        rh->min = rh->max - rh->hyst;
        return rh->max;
    }

    return value;

}
