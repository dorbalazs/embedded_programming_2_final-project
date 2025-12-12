#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_task_wdt.h"

#include "esp_adc/adc_continuous.h"

#include "common.h"
#include "adc_cli.h"
#include "running_hysteresis.h"
#include "running_average.h"
#include "linear_interpolation.h"

#define ADC_UNIT            ADC_UNIT_1
#define ADC_CONV_MODE       ADC_CONV_ALTER_UNIT
#define ADC_ATTEN           ADC_ATTEN_DB_6
#define ADC_BITWIDTH        SOC_ADC_DIGI_MAX_BITWIDTH
#define ADC_SAMPLING_FREQ   (20000)

#define ADC_OUTPUT_TYPE         ADC_DIGI_OUTPUT_FORMAT_TYPE1
#define ADC_GET_CHANNEL(p_data) ((p_data)->type1.channel)
#define ADC_GET_DATA(p_data)    ((p_data)->type1.data)

#define READ_LEN    256

// macro magic to get unit name as a string
#define ADC_UNIT_STRING_EXPAND(unit) #unit
#define ADC_UNIT_STR(unit) ADC_UNIT_STRING_EXPAND(unit)

// MACROS FROM MENUCONFIG
#define ADC_SEMAPHORE_TIMEOUT_MS CONFIG_ADC_SEMAPHORE_TIMEOUT_MS
#define ADC_TASK_DELAY_MS CONFIG_ADC_TASK_DELAY_MS
// END

static bool s_running = true;

static adc_channel_t s_adc_channels[] = {ADC_CHANNEL_0, ADC_CHANNEL_2};

static temperature_channel_params_t s_temperature_channels[NUMBER_OF_CHANNELS];

static const char *TAG = "ADC";
static TaskHandle_t s_task_handle;

static adc_continuous_handle_t s_adc_handle;
static uint8_t s_result[READ_LEN] = {0};

adc_errors_t s_adc_errors = {0};

static inline BaseType_t adc_channel_lookup( uint32_t ch, uint8_t *idx ) {

    if ( !idx ) {
        return pdFAIL;
    }

    for (uint8_t i = 0; i < NUMBER_OF_CHANNELS; i++ ) {
        if ( s_adc_channels[i] == ch ) {
            *idx = i;
            return pdPASS;
        }
    }

    return pdFAIL;
}

static void continuous_adc_init(
        adc_channel_t channels[NUMBER_OF_CHANNELS],
        adc_continuous_handle_t *out_handle
        ) {

    if (!out_handle) return;

    adc_continuous_handle_t handle = NULL;
    
    adc_continuous_handle_cfg_t handle_config = {
        .max_store_buf_size = 1024,
        .conv_frame_size = READ_LEN,
    };

    ESP_ERROR_CHECK(adc_continuous_new_handle(&handle_config, &handle));

    adc_continuous_config_t adc_config = {
        .sample_freq_hz = ADC_SAMPLING_FREQ,
        .conv_mode = ADC_CONV_MODE,
        .format = ADC_OUTPUT_TYPE,
        .pattern_num = NUMBER_OF_CHANNELS,
    };

    adc_digi_pattern_config_t adc_pattern[SOC_ADC_PATT_LEN_MAX] = {0};

    for ( uint8_t i = 0; i < NUMBER_OF_CHANNELS; i++ ) {

        adc_pattern[i].atten = ADC_ATTEN;
        adc_pattern[i].channel = s_adc_channels[i] & 0x7;
        adc_pattern[i].unit = ADC_UNIT;
        adc_pattern[i].bit_width = ADC_BITWIDTH;

        ESP_LOGI(TAG, "CONFIG: adc_pattern.atten is :%"PRIx8, adc_pattern[i].atten);
        ESP_LOGI(TAG, "CONFIG: adc_pattern.channel is :%"PRIx8, adc_pattern[i].channel);
        ESP_LOGI(TAG, "CONFIG: adc_pattern.unit is :%"PRIx8, adc_pattern[i].unit);

    }
    adc_config.adc_pattern = adc_pattern;
    ESP_ERROR_CHECK(adc_continuous_config(handle, &adc_config));

    *out_handle = handle;
    
}

static void temperature_channels_init( void ) {

    memset(s_result, 0xCC, READ_LEN);

    uint32_t ret_num;

    esp_err_t ret = adc_continuous_read(s_adc_handle, s_result, READ_LEN, &ret_num, pdMS_TO_TICKS(1000));

    if (ret == ESP_OK) {
        
        ESP_LOGI(TAG, "Successful reading from ADC during initialization");
        uint8_t limit = 0;

        for ( uint16_t i = 0; i < ret_num && limit < NUMBER_OF_CHANNELS; i += SOC_ADC_DIGI_RESULT_BYTES ) {

            adc_digi_output_data_t *p = (adc_digi_output_data_t*)&s_result[i];
            uint32_t chan = ADC_GET_CHANNEL(p);
            uint32_t data = ADC_GET_DATA(p);

            uint8_t idx;
            if ( adc_channel_lookup(chan, &idx) == pdFAIL ) {
                ESP_LOGW(TAG, "Invalid channel ("PRIu32") update requested during initialization", chan);
                continue;
            }

            ESP_LOGI(TAG, "Initializing channel %"PRIu8" (hw: %"PRIu32") with reading %"PRIu32, idx, chan, data);

            running_average_init(&s_temperature_channels[idx].running_average, data);
            running_hysteresis_init(&s_temperature_channels[idx].running_hyst, data);

            limit++;

        }

    }
    else {
        ESP_LOGW(TAG, "Failed to read from ADC during initialization: %s", esp_err_to_name(ret));
    }

    for ( uint8_t i = 0; i < NUMBER_OF_CHANNELS; i++ ) {
    
        s_temperature_channels[i].last_read_ts = 0;
        s_temperature_channels[i].value        = 0.0;

        s_temperature_channels[i].semaphore = xSemaphoreCreateBinary();
        xSemaphoreGive(s_temperature_channels[i].semaphore);

        linear_interpolation_from_nvs(&s_temperature_channels[i].linear_interpol, i);

    }

}

static void adc_reading_update( uint8_t channel, uint32_t data ) {

    if ( channel >= NUMBER_OF_CHANNELS ) {
        ESP_LOGW(TAG, "Trying to update invalid temperature channel: %d", channel);
        return;
    }

    if ( xSemaphoreTake(
                s_temperature_channels[channel].semaphore,
                pdMS_TO_TICKS(ADC_SEMAPHORE_TIMEOUT_MS)
                ) == pdPASS ) {

        s_temperature_channels[channel].raw = data;

        s_temperature_channels[channel].normalized = running_average_update(
                    &s_temperature_channels[channel].running_average,
                    running_hysteresis_update(
                        &s_temperature_channels[channel].running_hyst,
                        data
                    )
                );

        s_temperature_channels[channel].value = linear_interpolation_interpolate(
                    &s_temperature_channels[channel].linear_interpol,
                    s_temperature_channels[channel].normalized
                );

        time(&s_temperature_channels[channel].last_read_ts);

        xSemaphoreGive(s_temperature_channels[channel].semaphore);
    }
}

BaseType_t plugin_adc_get_normalized( uint8_t channel, uint16_t *ret ) {

    if ( !ret || channel >= NUMBER_OF_CHANNELS ) {
        return pdFAIL;
    }

    if ( xSemaphoreTake(
                s_temperature_channels[channel].semaphore,
                pdMS_TO_TICKS(ADC_SEMAPHORE_TIMEOUT_MS)
                ) == pdPASS ) {
        *ret = s_temperature_channels[channel].normalized;
        xSemaphoreGive(s_temperature_channels[channel].semaphore);
        return pdPASS;
    }

    return pdFAIL;

}

BaseType_t plugin_adc_get_temperature_value(
                uint8_t channel,
                float *ret,
                time_t *ts ) {

    if ( !ret || channel >= NUMBER_OF_CHANNELS ) {
        return pdFAIL;
    }

    if ( xSemaphoreTake(
                s_temperature_channels[channel].semaphore,
                pdMS_TO_TICKS(ADC_SEMAPHORE_TIMEOUT_MS)
                ) == pdPASS ) {
        *ret = s_temperature_channels[channel].value;
        if ( ts != NULL ) {
            *ts = s_temperature_channels[channel].last_read_ts;
        }

        xSemaphoreGive(s_temperature_channels[channel].semaphore);
        return pdPASS;
    }

    return pdFAIL;

}

static void plugin_adc_task_function(void *_params) {

    continuous_adc_init(s_adc_channels, &s_adc_handle);

    ESP_ERROR_CHECK(adc_continuous_start(s_adc_handle));

    temperature_channels_init();

    esp_err_t ret;
    uint32_t ret_num = 0;

    ESP_ERROR_CHECK(esp_task_wdt_add(s_task_handle));
    ESP_ERROR_CHECK(esp_task_wdt_status(s_task_handle));

    for (;;) {

        esp_task_wdt_reset();

        if (s_running) {

            memset(s_result, 0xCC, READ_LEN);

            ret = adc_continuous_read(s_adc_handle, s_result, READ_LEN, &ret_num, pdMS_TO_TICKS(100));

            if (ret == ESP_OK) {

                for ( uint16_t i = 0; i < ret_num; i+=SOC_ADC_DIGI_RESULT_BYTES ) {

                    adc_digi_output_data_t *p = (adc_digi_output_data_t*)&s_result[i];
                    uint32_t chan = ADC_GET_CHANNEL(p);
                    uint32_t data = ADC_GET_DATA(p);

                    if ( chan < SOC_ADC_CHANNEL_NUM(ADC_UNIT) ) {
                        uint8_t idx;
                        if ( adc_channel_lookup(chan, &idx) == pdFAIL) {
                            s_adc_errors.invalid_data++;
                        }
                        adc_reading_update(idx, data);
                    }
                    else {
                        s_adc_errors.invalid_data++;
                    }

                }

            }

            else if (ret == ESP_ERR_TIMEOUT) {
                s_adc_errors.timeout++;
            }

            else {
                s_adc_errors.no_available_data++;
            }

        }

        vTaskDelay(pdMS_TO_TICKS(ADC_TASK_DELAY_MS));
        
    }


}

BaseType_t plugin_adc_init(void) {

    adc_console_register( s_temperature_channels, &s_running, &s_adc_errors );

    return xTaskCreate(
            plugin_adc_task_function,
            "plugin_adc_task",
            4096,
            NULL,
            tskIDLE_PRIORITY + 2,
            &s_task_handle
    );
}

void plugin_adc_deinit() {

    vTaskDelete(s_task_handle);
    
    ESP_ERROR_CHECK(adc_continuous_stop(s_adc_handle));
    ESP_ERROR_CHECK(adc_continuous_deinit(s_adc_handle));

}

