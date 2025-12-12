idf_component_register(
                        SRCS "plugin_console.c"
                        PRIV_REQUIRES console esp_driver_uart fatfs esp_driver_usb_serial_jtag cmd_system cmd_wifi
                        INCLUDE_DIRS "include"
                      )
