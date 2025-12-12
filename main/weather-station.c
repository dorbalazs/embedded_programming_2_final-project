#include <stdio.h>

#include "plugin_console.h"
#include "plugin_adc.h"
#include "wind_sensor.h"
#include "mqtt_logger.h"
#include "cmd_wifi.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"

#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "MAIN";

static uint8_t s_task_mask = 0x00;

#define CONSOLE_MASK        0x01
#define ADC_MASK            0x02
#define WIND_SENSOR_MASK    0x04
#define MQTT_MASK           0x08

#define NVS_DEBUG
// #define DISABLE_WIFI

static void initialize_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK( nvs_flash_erase() );
        err = nvs_flash_init();
    }
    ESP_LOGI(TAG, "NVS flash init status: %s", esp_err_to_name(err));
    ESP_ERROR_CHECK(err);
}

#ifdef NVS_DEBUG
static void nvs_list_adc_namespace() {
    esp_err_t err;
    nvs_iterator_t it = NULL;

    err = nvs_entry_find("nvs", "AD", NVS_TYPE_ANY, &it);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "No NVS keys found in namespace 'AD'");
        return;
    }

    while (err == ESP_OK) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);   // fetch info

        ESP_LOGI("NVS", "Key: %s  | Type: %d", info.key, info.type);

        err = nvs_entry_next(&it);
    }
}
#endif

static void stop_tasks(void) {
    switch (s_task_mask) {
        case (MQTT_MASK | WIND_SENSOR_MASK | ADC_MASK | CONSOLE_MASK):
            mqtt_deinit();
        case (WIND_SENSOR_MASK | ADC_MASK | CONSOLE_MASK):
            wind_sensor_deinit();
        case (ADC_MASK | CONSOLE_MASK):
            plugin_adc_deinit();
        case (CONSOLE_MASK):
            plugin_console_deinit();
        default:
            return;
    }
}


void app_main(void)
{

    initialize_nvs();
#ifndef CONFIG_NVS_DEBUG_DISABLE
    nvs_list_adc_namespace();
#endif

    // initialize the console and WiFi
    if (plugin_console_init() != pdPASS) {
        ESP_LOGE(TAG, "Failed to create console task");
        goto error_handler;
    }

    s_task_mask |= CONSOLE_MASK;

#ifndef DISABLE_WIFI
    // wait for a successful WiFi connection
    xEventGroupWaitBits(
            wifi_event_group,
            CONNECTED_BIT,
            false,
            true,
            portMAX_DELAY
            );
#endif

    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&config);

    if (plugin_adc_init() != pdPASS) {
        ESP_LOGE(TAG, "Failed to create adc task");
        goto error_handler;
    }

    if (esp_netif_sntp_sync_wait(pdMS_TO_TICKS(10000)) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to update system time within 10s timeout");
        goto error_handler;
    }

    s_task_mask |= ADC_MASK;

    if (wind_sensor_init() != pdPASS) {
        ESP_LOGE(TAG, "Failed to create wind sensor task");
        goto error_handler;
    }

    s_task_mask |= WIND_SENSOR_MASK;

    if (mqtt_init() != pdPASS) {
        ESP_LOGE(TAG, "Failed to create MQTT task");
        goto error_handler;
    }

    s_task_mask |= MQTT_MASK;

    return;

error_handler:
    stop_tasks();
    return;

}
