idf_component_register(SRCS "wind_sensor.c" "wind_sensor_cli.c"
                    INCLUDE_DIRS "include"
                    PRIV_REQUIRES esp_timer driver console)
