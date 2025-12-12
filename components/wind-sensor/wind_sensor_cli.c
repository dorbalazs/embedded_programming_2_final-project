#include "esp_log.h"
#include "esp_console.h"

#include "wind_sensor_cli.h"

static wind_sensor_t *s_wind_sensor_reading;
static bool *s_running;

static const char *TAG = "WIND_SENSOR_CLI";

static inline void print_help(void) {
    arg_print_syntax(stdout, ARGTABLE, "\n");
    arg_print_glossary(stdout, ARGTABLE, "%-25s %s\n");
}

static inline void read(void) {

    printf("\nwind sensor task status: %s\n\n", *s_running ? "RUNNING" : "STOPPED");

    if (xSemaphoreTake(s_wind_sensor_reading->semaphore, pdMS_TO_TICKS(10)) == pdPASS) {
        printf("wind speed: %"PRIu8" km/h", s_wind_sensor_reading->frequency);
        xSemaphoreGive(s_wind_sensor_reading->semaphore);
        return;
    }

    ESP_LOGW(TAG, "Failed to get wind sensor reading. The shared resource semaphore is taken.");

}

static int command_handler(int argc, char *argv[]) {
    
    int nerrors = arg_parse(argc, argv, ARGTABLE);

    if (nerrors > 0) {
        arg_print_errors(stdout, wind_sensor_args.end, "wind sensor");
        return 0;
    }

    if ( wind_sensor_args.help->count > 0 ) {
        print_help();
        return 0;
    }

    if ( wind_sensor_args.read->count > 0 ) {
        read();
        return 0;
    }

    if ( wind_sensor_args.start->count > 0 ) {
        *s_running = true;
        return 0;
    }

    if ( wind_sensor_args.stop->count > 0 ) {
        *s_running = false;
        return 0;
    }

    print_help();
    return 0;

}

void wind_sensor_cli_register(wind_sensor_t *wind_sensor_reading, bool *running) {
    
    s_wind_sensor_reading = wind_sensor_reading;
    s_running = running;

    wind_sensor_args.help  = arg_litn("hH", "help", 0, 1, "Print this help message");
    wind_sensor_args.read  = arg_litn("rR", "read", 0, 1, "Display sensor task status and current value");
    wind_sensor_args.start = arg_litn("oO", "start", 0, 1, "Start wind sensor reading when stopeed");
    wind_sensor_args.stop  = arg_litn("sS", "stop", 0, 1, "Stop wind sensor reading when running");

    wind_sensor_args.end   = arg_end(5);

    if (arg_nullcheck(ARGTABLE) != 0) {
        ESP_LOGW(TAG, "Failed to allocate argtable. Insufficient memory");
        return;
    }

    esp_console_cmd_t wind_sensor_console_commands = {
        .argtable = ARGTABLE,
        .command  = "wind",
        .func     = command_handler,
        .help     = "Manage the wind sensor component"
    };

    ESP_ERROR_CHECK( esp_console_cmd_register(&wind_sensor_console_commands) );

}
