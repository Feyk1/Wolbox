idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash spi_flash esp_hw_support esp_driver_gpio core platform platform_esp config_service wifi_mgr provisioning api_server transport_telegram transport_worker
)

littlefs_create_partition_image(storage ../data FLASH_IN_PROJECT)
