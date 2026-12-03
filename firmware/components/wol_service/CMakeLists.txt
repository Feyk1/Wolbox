idf_component_register(
    SRCS "src/wol_service.c"
    INCLUDE_DIRS "include"
    REQUIRES core esp_netif lwip
)
