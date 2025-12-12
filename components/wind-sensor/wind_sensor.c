#include <stdint.h>

#include "wind_sensor.h"
#include "wind_sensor_cli.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"

#define SENSOR_PIN CONFIG_WIND_SENSOR_PIN
#define WIND_SENSOR_TASK_DELAY_MS CONFIG_WIND_SENSOR_TASK_DELAY_MS

static volatile uint64_t last_edge_us = 0;
static volatile uint8_t frequency_hz = 0;

static TaskHandle_t s_wind_sensor_task_handle;
static wind_sensor_t s_wind_sensor_data = {0};

static bool s_running = true;

static const char *TAG = "WIND_SENSOR";

static void IRAM_ATTR sensor_isr(void *arg) {

    if (s_running) {

        uint64_t now  = esp_timer_get_time();
        uint64_t prev = last_edge_us;
        last_edge_us  = now;

        if (prev != 0) {
            uint64_t period = now - prev;
            if (period > 0) {
                frequency_hz = (uint8_t)(1e6 / period);
            }
        }

    }
}

static void sensor_isr_init(void) {
    gpio_config_t config = {
        .pin_bit_mask = BIT64(SENSOR_PIN),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_POSEDGE,
    };
    gpio_config(&config);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(SENSOR_PIN, sensor_isr, NULL);
}

static void wind_sensor_task_function(void *args) {
    for (;;) {

        if (s_running) {

            if ( xSemaphoreTake(s_wind_sensor_data.semaphore, pdMS_TO_TICKS(10)) == pdPASS ) {

                s_wind_sensor_data.frequency = frequency_hz;
                time(&s_wind_sensor_data.timestamp);
                xSemaphoreGive(s_wind_sensor_data.semaphore);

            } else {

                ESP_LOGW(TAG, "Could not update wind sensor reading: the wind sensor data semaphore is taken");

            }

            vTaskDelay(pdMS_TO_TICKS(WIND_SENSOR_TASK_DELAY_MS));

        }
    }
}

BaseType_t wind_sensor_get_data(uint8_t *speed, time_t *timestamp) {

    if (speed == NULL) {
        ESP_LOGW(TAG, "Invalid pointer");
        return pdFAIL;
    }
    if ( xSemaphoreTake(s_wind_sensor_data.semaphore, pdMS_TO_TICKS(10)) == pdPASS ) {
        
        *speed = s_wind_sensor_data.frequency;

        if (timestamp != NULL) {
            *timestamp = s_wind_sensor_data.timestamp;
        }

        xSemaphoreGive(s_wind_sensor_data.semaphore);

        return pdPASS;

    } 

    ESP_LOGW(TAG, "Could not retrieve wind sensor speed: sensor data semaphore is taken");
    return pdFAIL;

}

BaseType_t wind_sensor_init(void) {
    
    s_wind_sensor_data.semaphore = xSemaphoreCreateBinary();
    xSemaphoreGive(s_wind_sensor_data.semaphore);

    sensor_isr_init();
    wind_sensor_cli_register(&s_wind_sensor_data, &s_running);

    return xTaskCreate(
            wind_sensor_task_function,
            "wind_sensor_task",
            4096,
            NULL,
            tskIDLE_PRIORITY + 1,
            &s_wind_sensor_task_handle
    ); 

}

void wind_sensor_deinit(void) {
    
    ESP_LOGE(TAG, "ERROR! Terminating wind sensor task");

    vTaskDelete(s_wind_sensor_task_handle);

}
