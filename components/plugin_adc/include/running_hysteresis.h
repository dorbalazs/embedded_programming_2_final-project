#ifndef RUNNING_HYSTERESIS_H
#define RUNNING_HYSTERESIS_H

#include <stdint.h>
#include "sdkconfig.h"

#define HYSTERESIS CONFIG_HYSTERESIS

#define MAX(x,y) ( (x) > (y) ? (x) : (y) )
#define MIN(x,y) ( (x) < (y) ? (x) : (y) )

typedef struct {
    uint32_t min;
    uint32_t max;
    uint32_t hyst;
} running_hyst_t;

void running_hysteresis_init( running_hyst_t *rh, uint32_t data );

uint32_t running_hysteresis_update( running_hyst_t *ra, uint32_t value );

#endif
