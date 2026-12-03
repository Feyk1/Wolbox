idf_component_register(
    SRCS "src/auth.c" "src/boot.c" "src/config.c" "src/crc32.c" "src/device.c"
         "src/mac.c" "src/oui.c" "src/scan_plan.c" "src/secret.c" "src/telegram.c" "src/wol.c"
    INCLUDE_DIRS "include"
    REQUIRES platform
)
