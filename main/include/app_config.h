/*
 * Air Quality Matter Sensor - Application Configuration
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <driver/gpio.h>

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Hardware Pin Configuration - ESP32-C6
// =============================================================================


// --- ESP32-C6 Pin Mapping Reference ---
// GPIO Number | Function
//   GPIO6     | I2C SCL (Clock)
//   GPIO7     | I2C SDA (Data)
//
// Note: These GPIOs are safe for I2C on most ESP32-C6 boards
// Verify your specific board doesn't use these for flash or other functions

// I2C Bus Configuration (Shared by all sensors)
#define APP_I2C_PORT            I2C_NUM_0
#define APP_I2C_SDA_PIN         GPIO_NUM_7  // I2C Data line
#define APP_I2C_SCL_PIN         GPIO_NUM_6  // I2C Clock line
#define APP_I2C_FREQ_HZ         100000      // 100kHz for sensor compatibility

// SPI Bus Configuration (E-Paper Display)
#define APP_SPI_HOST            SPI2_HOST
#define APP_EPAPER_MOSI_PIN     GPIO_NUM_21
#define APP_EPAPER_CLK_PIN      GPIO_NUM_20
#define APP_EPAPER_CS_PIN       GPIO_NUM_10
#define APP_EPAPER_DC_PIN       GPIO_NUM_11
#define APP_EPAPER_RST_PIN      GPIO_NUM_12
#define APP_EPAPER_BUSY_PIN     GPIO_NUM_13

// Status LED (WS2812 or simple GPIO)
#define APP_LED_GPIO            GPIO_NUM_8
#define APP_LED_COUNT           1

// Boot Button for factory reset
#define APP_BUTTON_GPIO         GPIO_NUM_9

// =============================================================================
// I2C Sensor Addresses
// =============================================================================
#define BME280_I2C_ADDR         0x76    // or 0x77 if SDO pin is high
#define BME680_I2C_ADDR         0x77    // or 0x76 if SDO pin is low
#define BMP280_I2C_ADDR         0x76    // or 0x77 if SDO pin is high
#define SHT4X_I2C_ADDR          0x44    // Fixed address
#define SGP40_I2C_ADDR          0x59    // Fixed address
#define SCD40_I2C_ADDR          0x62    // SCD40/SCD41 fixed address
#define SEN66_I2C_ADDR          0x6B    // SEN5x/SEN66 fixed address

// =============================================================================
// E-Paper Display Configuration (Waveshare 2.13" V2)
// =============================================================================
#define EPAPER_WIDTH            250
#define EPAPER_HEIGHT           122
#define EPAPER_COLOR_DEPTH      1       // 1-bit monochrome

// =============================================================================
// Sensor Polling Configuration
// =============================================================================
#define SENSOR_POLL_INTERVAL_MS         10000   // 10 seconds
#define DISPLAY_UPDATE_INTERVAL_MS      60000   // 1 minute (e-paper refresh)
#define MATTER_REPORT_INTERVAL_MS       30000   // 30 seconds for Matter reports

// =============================================================================
// Matter Device Configuration
// =============================================================================
#define MATTER_VENDOR_ID                0xFFF1  // Test vendor ID
#define MATTER_PRODUCT_ID               0x8001  // Custom product ID
#define MATTER_DEVICE_NAME              "Air Quality Sensor"
#define MATTER_HW_VERSION               1
#define MATTER_HW_VERSION_STRING        "1.0"

// Maximum number of sensor endpoints
#define MAX_SENSOR_ENDPOINTS            8

// =============================================================================
// Sensor Enable Flags (compile-time configuration)
// =============================================================================
#define ENABLE_BME280           1
#define ENABLE_BME680           1
#define ENABLE_BMP280           1
#define ENABLE_SHT4X            1
#define ENABLE_SGP40            1
#define ENABLE_SEN66            1

// =============================================================================
// Air Quality Thresholds (for display color coding)
// =============================================================================
#define AQI_GOOD_MAX            50
#define AQI_MODERATE_MAX        100
#define AQI_UNHEALTHY_SENS_MAX  150
#define AQI_UNHEALTHY_MAX       200
#define AQI_VERY_UNHEALTHY_MAX  300

#define PM25_GOOD_MAX           12.0f
#define PM25_MODERATE_MAX       35.4f
#define PM25_UNHEALTHY_MAX      55.4f

#ifdef __cplusplus
}
#endif