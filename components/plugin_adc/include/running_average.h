#ifndef RUNNING_AVERAGE_H
#define RUNNING_AVERAGE_H

#include <stdint.h>
#include "sdkconfig.h"

#define RUNNING_AVERAGE_BUF_SIZE_MAX CONFIG_RUNNING_AVERAGE_BUF_SIZE_MAX

typedef struct {
    uint32_t pos;
    uint32_t running_sum;
    uint32_t buf[RUNNING_AVERAGE_BUF_SIZE_MAX];
} running_average_t;

void running_average_init( running_average_t *ra, uint32_t value );

uint32_t running_average_update( running_average_t *ra, uint32_t value );

#endif
