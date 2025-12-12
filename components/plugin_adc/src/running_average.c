#include <string.h>

#include "running_average.h"

void running_average_init( running_average_t *ra, uint32_t value ) {

    if (!ra) return;

    ra->pos = 0;
    ra->running_sum = value * RUNNING_AVERAGE_BUF_SIZE_MAX;
    for ( uint8_t i = 0; i < RUNNING_AVERAGE_BUF_SIZE_MAX; i++ ) {
        ra->buf[i] = value;
    }
}

uint32_t running_average_update( running_average_t *ra, uint32_t value ) {

    if (!ra) return 0;

    ra->running_sum = ra->running_sum - ra->buf[ra->pos] + value;

    ra->buf[ra->pos] = value;

    ra->pos = (ra->pos + 1) % RUNNING_AVERAGE_BUF_SIZE_MAX;

    return ra->running_sum / RUNNING_AVERAGE_BUF_SIZE_MAX;

}
