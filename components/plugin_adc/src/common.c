#include "common.h"

#include "nvs.h"
#include "nvs_flash.h"

#include "esp_log.h"

#define NVS_AD_NAMESPACE "AD"
static const char *TAG = "ADC";

BaseType_t nvs_ad_namespace_open( nvs_handle_t *handle ) {

    esp_err_t err = nvs_open(NVS_AD_NAMESPACE, NVS_READWRITE, handle);

    if (err != ESP_OK) {
        ESP_LOGW(
                    TAG, "Failed to open NVS ADC namespace (%s): %s",
                    NVS_AD_NAMESPACE, esp_err_to_name(err)
                );
        return pdFAIL;
    }

    return pdPASS;

}
