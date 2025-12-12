#include "freertos/FreeRTOS.h"

#include "nvs.h"
#include "esp_log.h"

#include "common.h"
#include "linear_interpolation.h"

static const char *TAG = "ADC [linear interpolation]";

float linear_interpolation_interpolate( linear_interpol_t *li, uint32_t value ) {
    if ( !li->valid ) return 0.0;
    return li->y0 + ( (int)(value) - (int)(li->x0) ) * li->m;
}

bool linear_interpolation_validate( linear_interpol_t *li, uint8_t channel ) {

    if (!li || channel >= NUMBER_OF_CHANNELS) return false;

    int Y0_MIN;
    int Y0_MAX;
    int Y1_MIN;
    int Y1_MAX;

    switch (channel) {
        case 0:
            Y0_MIN = INNER_TEMPERATURE_MIN;
            Y0_MAX = INNER_TEMPERATURE_MIN + 5;
            Y1_MIN = INNER_TEMPERATURE_MAX - 5;
            Y1_MAX = INNER_TEMPERATURE_MAX;
            break;
         default:
            Y0_MIN = OUTER_TEMPERATURE_MIN;
            Y0_MAX = OUTER_TEMPERATURE_MIN + 5;
            Y1_MIN = OUTER_TEMPERATURE_MAX - 5;
            Y1_MAX = OUTER_TEMPERATURE_MAX;
    }

    bool is_valid = ( li->x0 < li->x1 ) &&
                    ( li->x1 < (1 << ADC_BITS) ) &&
                    ( li->y0 <= Y0_MAX && li->y0 >= Y0_MIN ) &&
                    ( li->y1 <= Y1_MAX && li->y1 >= Y1_MIN ) &&
                    ( li->y0 < li->y1) &&
                    ( li->m > 0 );

    li->valid = is_valid;

    return is_valid;
}

bool linear_interpolation_update(
                                    linear_interpol_t *li,
                                    int16_t x0,
                                    int16_t x1,
                                    float y0,
                                    float y1,
                                    float m,
                                    uint8_t channel
                                ) {
    if (!li) return false;

    li->x0 = x0;
    li->y0 = y0;
    li->x1 = x1;
    li->y1 = y1;
    li->m  = m;

    bool result = linear_interpolation_validate(li, channel);
    if ( !result )
        ESP_LOGW(TAG, "Invalid linear interpolation parameters on channel %d", channel);

    return result;

}

BaseType_t linear_interpolation_calibrate(
            linear_interpol_t *li,
            uint8_t idx,
            int16_t x,
            float y,
            uint8_t channel
        ) {

    if (!li) return pdFAIL;

    if ( idx == 0 ) {
        li->x0 = x;
        li->y0 = y;
        return pdPASS;
    }
    li->x1 = x;
    li->y1 = y;
    li->m = ( (float)( li->y1 - li->y0 ) / (float)(li->x1 - li->x0) );

    return ( linear_interpolation_validate(li, channel) ? pdPASS : pdFAIL );
}

BaseType_t linear_interpolation_from_nvs( linear_interpol_t *li, uint8_t channel ) {
 
    if (!li) return pdFAIL;

    if ( channel >= NUMBER_OF_CHANNELS ) {
        ESP_LOGW(TAG, "Trying to initialize from NVS for invalid channel (%d)", channel);
        return pdFAIL;
    }

    nvs_handle_t handle;
    if (nvs_ad_namespace_open(&handle) != pdPASS) {
        ESP_LOGI(TAG, "Failed to load from NVS");
        return pdFAIL;
    }

    char buffer[FLASH_KEY_BUFFER_SIZE];

    uint16_t x0;
    NVS_GET_PARAM(NVS_KEY_X0, channel, x0);
    uint16_t x1;
    NVS_GET_PARAM(NVS_KEY_X1, channel, x1);
    uint16_t y0;
    NVS_GET_PARAM(NVS_KEY_Y0, channel, y0);
    uint16_t y1;
    NVS_GET_PARAM(NVS_KEY_Y1, channel, y1);

    float y0_f = y0 / 100.0;
    float y1_f = y1 / 100.0;

    bool result = linear_interpolation_update(
            li,
            (int16_t)x0, (int16_t)x1,
            y0_f, y1_f,
            ( (float)( y1_f - y0_f ) / (float)(x1 - x0) ),  // calculate tg(alpha)
            channel
    );

    if (result)
        ESP_LOGI(TAG, "Successfully initialized from NVS (ch: %d)", channel);

    nvs_close(handle);
    return pdPASS;

key_error_handler:
    ESP_LOGW(TAG, "NVS key error for %s", buffer);
    nvs_close(handle);

    linear_interpol_t d = LINEAR_INTERPOLATION_GET_DEFAULT();
    *li = d;

    return pdFAIL;

}

BaseType_t linear_interpolation_dump_to_nvs( linear_interpol_t *li, uint8_t channel) {

    if (!li) return pdFAIL;
     
    if ( channel >= NUMBER_OF_CHANNELS ) {
        ESP_LOGW(TAG, "Trying to initialize from NVS for invalid channel (%d)", channel);
        return pdFAIL;
    }

    nvs_handle_t handle;
    if (nvs_ad_namespace_open(&handle) != pdPASS) {
        ESP_LOGI(TAG, "Failed to load from NVS");
        return pdFAIL;
    }

    char buffer[FLASH_KEY_BUFFER_SIZE];

    NVS_SET_PARAM(NVS_KEY_X0, channel, (uint16_t)(li->x0));
    NVS_SET_PARAM(NVS_KEY_X1, channel, (uint16_t)(li->x1));
    NVS_SET_PARAM(NVS_KEY_Y0, channel, (uint16_t)(li->y0 * 100.0));
    NVS_SET_PARAM(NVS_KEY_Y1, channel, (uint16_t)(li->y1 * 100.0));

    esp_err_t err = nvs_commit(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS commit failed: %s", esp_err_to_name(err));
        nvs_close(handle);
        return pdFAIL;
    }

    nvs_close(handle);
    return pdPASS;

key_error_handler:
    ESP_LOGW(TAG, "Cannot set parameter: %s", buffer);
    nvs_close(handle);
    return pdFAIL;

}
