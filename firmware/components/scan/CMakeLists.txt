idf_component_register(
    SRCS "src/scan.c"
    INCLUDE_DIRS "include"
    REQUIRES core platform esp_netif lwip
)
