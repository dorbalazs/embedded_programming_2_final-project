#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "esp_log.h"

#include "mqtt_client.h"

#include "wind_sensor.h"
#include "plugin_adc.h"
#include "mqtt_logger.h"

#include "cJSON.h"

#include <time.h>

static const char *TAG = "MQTT";

const char *certificate = (const char *)mosquitto_org_crt_start;

static bool s_mqtt_connected = false;
static TaskHandle_t s_mqtt_task_handle;

static esp_mqtt_client_handle_t s_client;

static void mqtt_event_handler(void *_handler_args,
                               esp_event_base_t _base,
                               int32_t event_id,
                               void *_event_data) {

    switch ((esp_mqtt_event_id_t)event_id) {

        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT connected");
            s_mqtt_connected = true;
            return;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "MQTT disconnected");
            s_mqtt_connected = false;
            return;

        default:
            return;

    }

}

static BaseType_t create_payload(char **payload) {
    
    if (!payload) return pdFAIL;

    cJSON *root = cJSON_CreateObject();
    
    if (!root) {
        ESP_LOGW(TAG, "Failed to create JSON object for MQTT payload");
        return pdFAIL;
    }

    float inner_temperature, outer_temperature;
    time_t inner_timestamp, outer_timestamp;

    if (plugin_adc_get_temperature_value(0,
                                         &inner_temperature,
                                         &inner_timestamp) != pdPASS) {
        ESP_LOGW(TAG, "Failed to get inner temperature reading to send to MQTT broker");
        return pdFAIL;
    }

    if (plugin_adc_get_temperature_value(1,
                                         &outer_temperature,
                                         &outer_timestamp) != pdPASS) {
        ESP_LOGW(TAG, "Failed to get outer temperature reading to send to MQTT broker");
        return pdFAIL;
    }

    uint8_t windspeed;
    time_t wind_timestamp;

    if (wind_sensor_get_data(&windspeed, &wind_timestamp) != pdPASS) {
        ESP_LOGW(TAG, "Failed to get wind speed reading to send to MQTT broker");
        return pdFAIL;
    }

    cJSON *inner_temperature_obj = cJSON_CreateObject();
    cJSON *outer_temperature_obj = cJSON_CreateObject();
    cJSON *windspeed_obj         = cJSON_CreateObject();

    cJSON_AddNumberToObject(inner_temperature_obj, "temperature", inner_temperature);
    cJSON_AddNumberToObject(inner_temperature_obj, "timestamp",   inner_timestamp);

    cJSON_AddNumberToObject(outer_temperature_obj, "temperature", outer_temperature);
    cJSON_AddNumberToObject(outer_temperature_obj, "timestamp",   outer_timestamp);

    cJSON_AddNumberToObject(windspeed_obj, "speed",     windspeed);
    cJSON_AddNumberToObject(windspeed_obj, "timestamp", wind_timestamp);

    cJSON_AddItemToObjectCS(root, "inner_temperature", inner_temperature_obj);
    cJSON_AddItemToObjectCS(root, "outer_temperature", outer_temperature_obj);
    cJSON_AddItemToObjectCS(root, "wind_speed", windspeed_obj);

    *payload = cJSON_PrintUnformatted(root);

#ifdef MQTT_MESSAGE_DEBUG
    char *pretty = cJSON_Print(root);
    printf("sending: \n%s\n", pretty);
    cJSON_free(pretty);
#endif

    cJSON_Delete(root);

    return pdPASS;

}

static void mqtt_task_function(void *args) {

    char *json_payload;

    for (;;) {
        
        if (s_mqtt_connected) {
            
            if (create_payload(&json_payload) == pdPASS) {

                int message_id = esp_mqtt_client_enqueue(s_client,
                                        "PTE-MIK/weather-station",
                                        json_payload,
                                        0,
                                        1,
                                        0,
                                        false
                                        );

                switch (message_id) {
                    case -2:
                        ESP_LOGW(TAG, "Could not enqueue MQTT message: outbox is full");
                        break;
                    case -1:
                        ESP_LOGW(TAG, "Could not enqueue MQTT message: failure occured");
                        break;
                    default:
#ifdef MQTT_MESSAGE_DEBUG
                        ESP_LOGI(TAG, "MQTT message enqueued");
#endif
                        break;
                }

                cJSON_free(json_payload);

            } else {
                
                ESP_LOGW(TAG, "Failed to create JSON payload string");

            }

        }

        vTaskDelay(pdMS_TO_TICKS(MQTT_TASK_DELAY_MS));

    }

}

BaseType_t mqtt_init() {
 
    esp_mqtt_client_config_t mqtt_config = {
        .broker = {
            .address.uri              = BROKER_URL,
            .verification.certificate = certificate,
        }
    };

    s_client = esp_mqtt_client_init(&mqtt_config);

    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);

    return xTaskCreate(
            mqtt_task_function,
            "mqtt_logger_task",
            4096,
            NULL,
            tskIDLE_PRIORITY + 1,
            &s_mqtt_task_handle
    );

}

void mqtt_deinit() {

    vTaskDelete(s_mqtt_task_handle);

    ESP_ERROR_CHECK(esp_mqtt_client_stop(s_client));
    ESP_ERROR_CHECK(esp_mqtt_client_destroy(s_client));

}
