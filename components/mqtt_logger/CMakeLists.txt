idf_component_register(
    SRCS "mqtt_logger.c"
    PRIV_REQUIRES mqtt nvs_flash esp_netif wind-sensor plugin_adc json
    INCLUDE_DIRS "include"
    EMBED_TXTFILES "mosquitto.org.crt"
)
