#include "freertos/FreeRTOS.h"

#include "sdkconfig.h"

#define BROKER_URL CONFIG_BROKER_URL
#define MQTT_TASK_DELAY_S  CONFIG_MQTT_TASK_DELAY_S
#define MQTT_TASK_DELAY_MS MQTT_TASK_DELAY_S*1000

#if CONFIG_BROKER_CERTIFICATE_OVERRIDDEN == 1
extern const uint8_t mosquittor_org_crt_start[] = "-----BEGIN CERTIFICATE-----\n" CONFIG_BROKER_CERTIFICATE_OVERRIDE "\n-----END CERTIFICATE-----";
#else
extern const uint8_t mosquitto_org_crt_start[] asm("_binary_mosquitto_org_crt_start");
extern const uint8_t mosquitto_org_crt_stop[]  asm("_binary_mosquitto_org_crt_stop");
#endif

BaseType_t mqtt_init(void);
void mqtt_deinit(void);
