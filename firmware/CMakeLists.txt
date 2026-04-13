cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD octolamp_plasma2350w CACHE STRING "Pico SDK board target")
list(APPEND PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)

include(cmake/pico_sdk_import.cmake)

project(octolamp_firmware C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (PICO_SDK_VERSION_STRING VERSION_LESS "2.2.0")
    message(FATAL_ERROR "Raspberry Pi Pico SDK version 2.2.0 or newer is required. Found ${PICO_SDK_VERSION_STRING}.")
endif ()

set(OCTOLAMP_LED_COUNT 300 CACHE STRING "Maximum supported number of WS2812 LEDs for this firmware build")
if (NOT OCTOLAMP_LED_COUNT MATCHES "^[0-9]+$")
    message(FATAL_ERROR "OCTOLAMP_LED_COUNT must be a positive integer.")
endif ()
if (OCTOLAMP_LED_COUNT EQUAL 0)
    message(FATAL_ERROR "OCTOLAMP_LED_COUNT must be greater than zero.")
endif ()

set(OCTOLAMP_DEFAULT_LED_COUNT 160 CACHE STRING "Default active number of WS2812 LEDs before any saved selection is restored")
if (NOT OCTOLAMP_DEFAULT_LED_COUNT MATCHES "^[0-9]+$")
    message(FATAL_ERROR "OCTOLAMP_DEFAULT_LED_COUNT must be a positive integer.")
endif ()
if (OCTOLAMP_DEFAULT_LED_COUNT EQUAL 0)
    message(FATAL_ERROR "OCTOLAMP_DEFAULT_LED_COUNT must be greater than zero.")
endif ()
if (OCTOLAMP_DEFAULT_LED_COUNT GREATER OCTOLAMP_LED_COUNT)
    message(FATAL_ERROR "OCTOLAMP_DEFAULT_LED_COUNT must be less than or equal to OCTOLAMP_LED_COUNT.")
endif ()

set(OCTOLAMP_DEFAULT_ANIMATION_MODE "RAINBOW_CHASE" CACHE STRING "Default animation mode before any portal selection")
set_property(
    CACHE OCTOLAMP_DEFAULT_ANIMATION_MODE
    PROPERTY STRINGS
    RAINBOW_CHASE
    RAINBOW_FADE
    AURORA
    SUNSET_PULSE
    TWINKLE
)
if (OCTOLAMP_DEFAULT_ANIMATION_MODE STREQUAL "RAINBOW_CHASE")
    set(OCTOLAMP_DEFAULT_ANIMATION_MODE_TOKEN OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE)
elseif (OCTOLAMP_DEFAULT_ANIMATION_MODE STREQUAL "RAINBOW_FADE")
    set(OCTOLAMP_DEFAULT_ANIMATION_MODE_TOKEN OCTOLAMP_ANIMATION_MODE_RAINBOW_FADE)
elseif (OCTOLAMP_DEFAULT_ANIMATION_MODE STREQUAL "AURORA")
    set(OCTOLAMP_DEFAULT_ANIMATION_MODE_TOKEN OCTOLAMP_ANIMATION_MODE_AURORA)
elseif (OCTOLAMP_DEFAULT_ANIMATION_MODE STREQUAL "SUNSET_PULSE")
    set(OCTOLAMP_DEFAULT_ANIMATION_MODE_TOKEN OCTOLAMP_ANIMATION_MODE_SUNSET_PULSE)
elseif (OCTOLAMP_DEFAULT_ANIMATION_MODE STREQUAL "TWINKLE")
    set(OCTOLAMP_DEFAULT_ANIMATION_MODE_TOKEN OCTOLAMP_ANIMATION_MODE_TWINKLE)
else ()
    message(
        FATAL_ERROR
        "OCTOLAMP_DEFAULT_ANIMATION_MODE must be one of: RAINBOW_CHASE, RAINBOW_FADE, AURORA, SUNSET_PULSE, TWINKLE."
    )
endif ()

set(OCTOLAMP_CAPTIVE_PORTAL_SSID "Octolamp Setup" CACHE STRING "SSID exposed by the RM2 captive portal access point")
if (OCTOLAMP_CAPTIVE_PORTAL_SSID STREQUAL "")
    message(FATAL_ERROR "OCTOLAMP_CAPTIVE_PORTAL_SSID must not be empty.")
endif ()

option(OCTOLAMP_ENABLE_USB_STDIO "Enable USB stdio support" ON)
option(OCTOLAMP_ENABLE_UART_STDIO "Enable UART stdio support" OFF)
set(
    OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS
    5000
    CACHE STRING
    "Milliseconds to wait for a host USB CDC connection during startup when USB stdio is enabled"
)
if (NOT OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS MATCHES "^-?[0-9]+$")
    message(FATAL_ERROR "OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS must be an integer.")
endif ()
if (OCTOLAMP_ENABLE_USB_STDIO AND NOT DEFINED PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS)
    set(PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS ${OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS})
endif ()

configure_file(
    ${CMAKE_CURRENT_LIST_DIR}/config/octolamp_config.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/octolamp/config.h
    @ONLY
)

pico_sdk_init()

if (OCTOLAMP_ENABLE_USB_STDIO AND NOT TARGET pico_stdio_usb)
    message(
        FATAL_ERROR
        "OCTOLAMP_ENABLE_USB_STDIO is ON, but Pico SDK USB stdio support is unavailable. Initialize TinyUSB under ${PICO_SDK_PATH}/lib/tinyusb (for example: git submodule update --init --recursive -- lib/tinyusb from ${PICO_SDK_PATH})."
    )
endif ()

add_executable(octolamp_firmware
    src/animation/animation_mode.c
    src/app.c
    src/connectivity/connectivity.c
    src/connectivity/dhcpserver.c
    src/connectivity/dnsserver.c
    src/led/led_strip.c
    src/main.c
    src/platform/board.c
    src/storage/storage.c
)

pico_generate_pio_header(octolamp_firmware ${CMAKE_CURRENT_LIST_DIR}/src/led/ws2812.pio)

target_include_directories(octolamp_firmware PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/generated
    ${PICO_LWIP_PATH}/src/include
    ${PICO_SDK_PATH}/lib/cyw43-driver/src
    ${PICO_SDK_PATH}/src/rp2_common/pico_async_context/include
    ${PICO_SDK_PATH}/src/rp2_common/pico_lwip/include
    ${PICO_SDK_PATH}/src/rp2_common/pico_cyw43_arch/include
    ${PICO_SDK_PATH}/src/rp2_common/pico_cyw43_driver/include
    ${PICO_SDK_PATH}/src/rp2_common/pico_rand/include
    ${PICO_EXAMPLES_PATH}/pico_w/wifi
    ${PICO_EXAMPLES_PATH}/pico_w/wifi/access_point
)

target_link_libraries(octolamp_firmware PRIVATE
    hardware_clocks
    hardware_flash
    hardware_pio
    hardware_sync
    pico_cyw43_arch_lwip_threadsafe_background
    pico_rand
    pico_stdlib
)

target_compile_definitions(octolamp_firmware PRIVATE
    CYW43_LWIP=1
    PICO_CYW43_ARCH_THREADSAFE_BACKGROUND=1
)

target_compile_options(octolamp_firmware PRIVATE
    -Wall
    -Wextra
    -Wshadow
    -Wconversion
)

pico_enable_stdio_uart(octolamp_firmware ${OCTOLAMP_ENABLE_UART_STDIO})
pico_enable_stdio_usb(octolamp_firmware ${OCTOLAMP_ENABLE_USB_STDIO})
pico_add_extra_outputs(octolamp_firmware)
