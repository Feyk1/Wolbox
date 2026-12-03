idf_component_register(
    SRCS "src/platform_esp.c" "src/crypto_esp.c" "src/kv_nvs.c"
    INCLUDE_DIRS "include"
    REQUIRES platform esp_timer esp_hw_support esp_system nvs_flash mbedtls
)
