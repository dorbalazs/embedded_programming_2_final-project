file(GLOB SRC_FILES "src/*.c")

idf_component_register(
    SRCS          ${SRC_FILES}
    PRIV_REQUIRES "esp_adc" "console" "nvs_flash"
    INCLUDE_DIRS  "include"
)
