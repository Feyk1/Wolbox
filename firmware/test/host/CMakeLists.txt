cmake_minimum_required(VERSION 3.16)

project(wolbox_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(OpenSSL REQUIRED)

enable_testing()

add_library(wolbox_core STATIC
    ../../components/core/src/auth.c
    ../../components/core/src/boot.c
    ../../components/core/src/config.c
    ../../components/core/src/crc32.c
    ../../components/core/src/device.c
    ../../components/core/src/mac.c
    ../../components/core/src/oui.c
    ../../components/core/src/scan_plan.c
    ../../components/core/src/secret.c
    ../../components/core/src/telegram.c
    ../../components/core/src/wol.c
)

target_include_directories(wolbox_core PUBLIC
    ../../components/core/include
    ../../components/platform/include
)

target_compile_options(wolbox_core PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

add_library(test_support STATIC test_support.c)
target_include_directories(test_support PUBLIC
    ../../components/core/include
    ../../components/platform/include
)
target_link_libraries(test_support PUBLIC wolbox_core OpenSSL::Crypto)
target_compile_options(test_support PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

foreach(test_name auth boot config crc32 device mac oui scan_plan secret telegram wol)
    add_executable(test_${test_name} test_${test_name}.c)
    target_link_libraries(test_${test_name} PRIVATE test_support)
    target_compile_options(test_${test_name} PRIVATE
        -Wall -Wextra -Wpedantic -Werror
    )
    add_test(NAME test_${test_name} COMMAND test_${test_name})
endforeach()
