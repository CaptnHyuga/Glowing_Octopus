cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "1.0.0")
set(PROJECT_VER_NUMBER 1)

# =============================================================================
# ESP-Matter Path Configuration
# =============================================================================
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "ESP_MATTER_PATH not set. Please source the export.sh from the esp-matter directory.")
endif()
set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})
set(MATTER_SDK_PATH "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip")

# Device HAL for ESP32-C6
if(NOT DEFINED ENV{ESP_MATTER_DEVICE_PATH})
    set(ENV{ESP_MATTER_DEVICE_PATH} "${ESP_MATTER_PATH}/device_hal/device/esp32c6_devkit_c")
endif()

# =============================================================================
# Component Directories
# =============================================================================
# We use the IDF component manager (via `main/idf_component.yml`) to fetch
# esp-idf-lib sensor components. Do NOT hardcode local esp-idf-lib paths here.
set(EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/components/esp_matter"
    "${ESP_MATTER_PATH}/device_hal/device"
    "${ESP_MATTER_PATH}/device_hal/led_driver"
    "${ESP_MATTER_PATH}/device_hal/button_driver"
    "${ESP_MATTER_PATH}/examples/common"
    "${MATTER_SDK_PATH}/config/esp32/components"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(air-quality-matter)

# =============================================================================
# Compile Options for Matter/CHIP
# =============================================================================
idf_build_set_property(CXX_COMPILE_OPTIONS "-std=gnu++17;-Os;-DCHIP_HAVE_CONFIG_H;-Wno-overloaded-virtual;-Wno-unused-variable" APPEND)
idf_build_set_property(C_COMPILE_OPTIONS "-Os;-Wno-unused-variable" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-format-nonliteral;-Wno-format-security;-Wno-missing-field-initializers" APPEND)