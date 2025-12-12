#include <inttypes.h>

#include "adc_cli.h"
#include "common.h"
#include "plugin_adc.h"
#include "linear_interpolation.h"

#include "nvs.h"
#include "nvs_flash.h"
#include "esp_console.h"

#include "esp_log.h"

#define CHANNEL_CHECK(ch) do {                                          \
                            if ( ch >= NUMBER_OF_CHANNELS ) {           \
                                printf("Channel index out of range\n"); \
                                return;                                 \
                            }                                           \
                          } while ( 0 )                                 \
                        

static const char *TAG = "ADC_CLI";

static temperature_channel_params_t *s_temperature_channel_params;
static bool *s_running;
static adc_errors_t *s_adc_errors;

static void print_help(void) {
    arg_print_syntax(stdout, ARGTABLE, "\n");
    arg_print_glossary(stdout, ARGTABLE, "%-25s %s\n");
}

static inline void print_status(uint8_t ch) {

    CHANNEL_CHECK(ch);

    printf(
            "\nADC task status: %s\n\n", *s_running ? "Running..." : "Stopped"
          );

    if (xSemaphoreTake(
                s_temperature_channel_params[ch].semaphore,
                pdMS_TO_TICKS(10))
    ) {

        temperature_channel_params_t *temp_ch = &s_temperature_channel_params[ch];

        printf(
                "CHANNEL %"PRIu8":\n\t"
                    "raw\t%"PRIu32"\n\t"
                    "normalized\t%"PRIu32"\n\t"
                    "interpolated\t%.2f\n\t"
                    "RUNNING HYSTERESIS:\n\t\t"
                        "minumum\t%"PRIu32"\n\t\t"
                        "maximum\t%"PRIu32"\n\t\t"
                        "delta\t%"PRIu32"\n\t"
                    "RUNNING AVERAGE:\n\t\t"
                        "index\t%"PRIu32"\n\t\t"
                        "running sum\t%"PRIu32"\n\t"
                    "LINEAR INTERPOLATION:\n\t\t"
                        "%s\n\t\t"
                        "x0\t%"PRIi16"\n\t\t"
                        "x1\t%"PRIi16"\n\t\t"
                        "y0\t%.4f\n\t\t"
                        "y1\t%.4f\n\t\t"
                        "m\t%.4f\n",
                ch,
                temp_ch->raw,
                temp_ch->normalized,
                temp_ch->value,
                temp_ch->running_hyst.min,
                temp_ch->running_hyst.max,
                temp_ch->running_hyst.hyst,
                temp_ch->running_average.pos,
                temp_ch->running_average.running_sum,
                temp_ch->linear_interpol.valid ? "VALID" : "INVALID",
                temp_ch->linear_interpol.x0,
                temp_ch->linear_interpol.x1,
                temp_ch->linear_interpol.y0,
                temp_ch->linear_interpol.y1,
                temp_ch->linear_interpol.m
              );
        xSemaphoreGive(s_temperature_channel_params[ch].semaphore);
    }

    else {

        ESP_LOGW(TAG, "Failed to report status: channel %"PRIu8" semaphore is taken", ch);

    }
}

static void calibrate(uint8_t ch, uint8_t point_idx, double value) {

    CHANNEL_CHECK(ch);
    
    uint16_t adc_normalized;

    if ( plugin_adc_get_normalized(ch, &adc_normalized) == pdFAIL ) {
        ESP_LOGW(TAG, "Could not get normalized ADC value for calibration on channel %"PRIu8, ch);
        return;
    } 

    if (xSemaphoreTake(
                s_temperature_channel_params[ch].semaphore,
                pdMS_TO_TICKS(10))
    ) {
        BaseType_t result = linear_interpolation_calibrate(
            &s_temperature_channel_params[ch].linear_interpol,
            point_idx,
            adc_normalized,
            (float)value,
            ch
        );
        if ( result == pdFAIL ) {
            ESP_LOGW(TAG, "Invalid linear interpolation parameters");
        }
        xSemaphoreGive(s_temperature_channel_params[ch].semaphore);
    }

}

static void write(uint8_t ch) {
 
    CHANNEL_CHECK(ch);

    if (xSemaphoreTake(
                s_temperature_channel_params[ch].semaphore,
                pdMS_TO_TICKS(10))
    ) {
        BaseType_t result = linear_interpolation_dump_to_nvs(
                    &s_temperature_channel_params[ch].linear_interpol,
                    ch
                );
        if ( result == pdFAIL ) {
            ESP_LOGW(TAG, "Dumping linear interpolation config to NVS was unsuccessful");
        }
        xSemaphoreGive(s_temperature_channel_params[ch].semaphore);
    }

}

static void read( uint8_t ch ) {

    CHANNEL_CHECK(ch);

    if (xSemaphoreTake(
                s_temperature_channel_params[ch].semaphore,
                pdMS_TO_TICKS(10))
    ) {
        BaseType_t result = linear_interpolation_from_nvs(
                    &s_temperature_channel_params[ch].linear_interpol,
                    ch
                );
        if ( result == pdFAIL ) {
            ESP_LOGW(TAG, "Reading linear interpolation config from NVS was unsuccessful");
        }
        xSemaphoreGive(s_temperature_channel_params[ch].semaphore);
    }

}

static inline void print_errors( void ) {
    
    printf( 
            "ERRORS:\n\t"
            "conversion error\t%"PRIu32"\n\t"
            "invalid channel error\t%"PRIu32"\n\t"
            "timeout\t%"PRIu32"\n\t"
            "invalid data:\t%"PRIu32"\n\t"
            "no available data:\t%"PRIu32"\n",
            s_adc_errors->conversion,
            s_adc_errors->channel,
            s_adc_errors->timeout,
            s_adc_errors->invalid_data,
            s_adc_errors->no_available_data
    );

}

static int adc_command_handler(int argc, char *argv[]) {
    
    int nerrors = arg_parse(argc, argv, ARGTABLE);

    if (nerrors > 0) {
        arg_print_errors(stdout, adc_args.end, "adc");
        return 0;
    }

    if ( adc_args.help->count > 0 ) {
        print_help();
        return 0;
    }

    if ( adc_args.status->count > 0 ) {

        if (adc_args.channel->count > 0) {
            print_status(adc_args.channel->ival[0]);
        } else {
            print_status(0);
        }
        return 0;

    }

    if ( adc_args.calibrate->count > 0 ) {

        if (adc_args.channel->count > 0 && adc_args.y0->count > 0) {
            
            // set first point in calibration
            calibrate(adc_args.channel->ival[0], 0, adc_args.y0->dval[0]);

        } else if (adc_args.channel->count > 0 && adc_args.y1->count > 0) {

            // set second point in calibration
            calibrate(adc_args.channel->ival[0], 1, adc_args.y1->dval[0]);

        } else if (adc_args.channel->count > 0) {
            printf("Please provide the calibration value!\n");
        } else {
            printf("Please provide channel index and calibration value\n");
        }
        return 0;

    }

    if ( adc_args.write->count > 0 ) {
        if ( adc_args.channel->count > 0 ) {
            write(adc_args.channel->ival[0]);
        } else {
            // defaults to channel 0
            write(0);
        }
        return 0;
    }

    if ( adc_args.read->count > 0 ) {
        if ( adc_args.channel->count > 0 ) {
            read(adc_args.channel->ival[0]);       
        } else {  
            read(0);
        }
        return 0;
    }

    if ( adc_args.start->count > 0 ) {
        *s_running = true;
        return 0;
    }

    if ( adc_args.stop->count > 0 ) {
        *s_running = false;
        return 0;
    }

    if ( adc_args.errors->count > 0 ) {
        print_errors();
        return 0;
    }

    print_help();
    return 0;
}

void adc_console_register(
        temperature_channel_params_t external_adc_status[NUMBER_OF_CHANNELS],
        bool *running,
        adc_errors_t *external_adc_errors
        ) {

    // try to open NVS namespace
    nvs_handle_t handle;
    nvs_ad_namespace_open(&handle);
    // if not successful, don't bother trying to init the adc cli
    if (!handle) {
        return;
    }
    nvs_close(handle);

    // TOP
    adc_args.help   = arg_litn("hH", "help", 0, 1, "Print this help message");
    adc_args.status = arg_litn("sS", "status", 0, 1, "Print status of ADC conversion");
    
    // calibration
    adc_args.calibrate = arg_litn("lL", "lerp", 0, 1, "Calibrate the adc channel");

    // calibration parameters
    adc_args.y0 = arg_dbln(NULL, "y0", "<n>", 0, 1, "Second coordinate of first point for linear interpolation");
    adc_args.y1 = arg_dbln(NULL, "y1", "<n>", 0, 1, "Second coordinate of second point for linear interpolation");

    adc_args.write = arg_litn("wW", "write", 0, 1, "Verify and write the ADC channel calibration to flash");
    adc_args.read  = arg_litn("rR", "read", 0, 1, "Retrieve the ADC channel calibration data from flash");

    adc_args.channel = arg_intn("cC", "channel", "<n>", 0, 1, "Selects the ADC channel to perform the operations on");

    adc_args.start = arg_litn(NULL, "start", 0, 1, "Starts the ADC conversion task back up");
    adc_args.stop  = arg_litn(NULL, "stop", 0, 1, "Stops the ADC conversion task");

    adc_args.errors = arg_litn("eE", "errors", 0, 1, "Displays the number of errors that occured during ADC conversion runtime");

    adc_args.end = arg_end(10);

    if (arg_nullcheck(ARGTABLE) != 0) {
        ESP_LOGW(TAG, "Failed to allocate argtable - Insufficient memory");
        return;
    }

    s_temperature_channel_params = external_adc_status;
    s_running = running;
    s_adc_errors = external_adc_errors;

    esp_console_cmd_t adc_console_commands = {
        .argtable = ARGTABLE,
        .command  = "adc",
        .func     = adc_command_handler,
        .help     = "Configure the ADC conversion parameters"
    };

    ESP_ERROR_CHECK( esp_console_cmd_register(&adc_console_commands) );

}
