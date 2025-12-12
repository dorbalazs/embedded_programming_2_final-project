#ifndef WIND_SENSOR_CLI_H
#define WIND_SENSOR_CLI_H

#include <stdbool.h>

#include "common.h"

#include "argtable3/argtable3.h"

#define ARGTABLE ((void*)&wind_sensor_args)

static struct {
    
    // help
    struct arg_lit *help;

    // print wind sensor reading
    struct arg_lit *read;

    // stop wind sensor readings
    struct arg_lit *start;

    // start wind sensor readings
    struct arg_lit *stop;

    struct arg_end *end;

} wind_sensor_args;

void wind_sensor_cli_register(wind_sensor_t *wind_sensor_reading, bool *running);

#endif
