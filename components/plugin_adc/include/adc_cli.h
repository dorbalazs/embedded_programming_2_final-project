#ifndef ADC_CLI_H
#define ADC_CLI_H

#include "argtable3/argtable3.h"

#include "common.h"

#define ARGTABLE ((void*)&adc_args)

static struct {
        
        // HELP
        struct arg_lit *help;

        // print all data belonging to channel
        struct arg_lit *status;

        // calibrate subcommand
        struct arg_lit *calibrate;
        struct arg_dbl *y0, *y1;

        // write to flash subcommand
        struct arg_lit *write;

        // read from flash subcommand
        struct arg_lit *read;

        // the channel argument belonging to all previous commands
        struct arg_int *channel;

        // start ADC conversion task subcommand
        struct arg_lit *start;

        // stop ADC conversion task subcommand
        struct arg_lit *stop;

        // displays the errors that occured during the ADC conversions
        struct arg_lit *errors;

        struct arg_end *end;

} adc_args;

void adc_console_register(
        temperature_channel_params_t external_temperature_channel_params[NUMBER_OF_CHANNELS],
        bool *running,
        adc_errors_t *external_adc_errors
        );

#endif
