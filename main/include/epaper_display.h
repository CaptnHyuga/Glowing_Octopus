/**
 * @file epaper_display.h
 * @brief Waveshare 2.13" V2 E-Paper Display Driver for ESP32-C6
 * 
 * Real hardware implementation integrated from New folder (3)
 * Driver for 250x122 pixel e-paper display using SPI interface.
 * Optimized for low power operation with Matter sensor data display.
 * 
 * Hardware: Waveshare 2.13inch e-Paper V2 (SSD1680 controller)
 * Resolution: 122 x 250 pixels (portrait)
 * Interface: 4-wire SPI
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Display Configuration
// =============================================================================

#include "app_config.h" // Use display config from app_config.h
#define EPAPER_BUFFER_SIZE  ((EPAPER_WIDTH * EPAPER_HEIGHT) / 8)

// GPIO Pin Configuration (ESP32-C6 defaults)
#ifndef CONFIG_EPAPER_SPI_MOSI_GPIO
#define CONFIG_EPAPER_SPI_MOSI_GPIO     19
#endif
#ifndef CONFIG_EPAPER_SPI_CLK_GPIO
#define CONFIG_EPAPER_SPI_CLK_GPIO      18
#endif
#ifndef CONFIG_EPAPER_CS_GPIO
#define CONFIG_EPAPER_CS_GPIO           10
#endif
#ifndef CONFIG_EPAPER_DC_GPIO
#define CONFIG_EPAPER_DC_GPIO           9
#endif
#ifndef CONFIG_EPAPER_RST_GPIO
#define CONFIG_EPAPER_RST_GPIO          8
#endif
#ifndef CONFIG_EPAPER_BUSY_GPIO
#define CONFIG_EPAPER_BUSY_GPIO         11
#endif

// =============================================================================
// Data Structures
// =============================================================================

typedef struct {
    gpio_num_t mosi_pin;
    gpio_num_t clk_pin;
    gpio_num_t cs_pin;
    gpio_num_t dc_pin;
    gpio_num_t rst_pin;
    gpio_num_t busy_pin;
    spi_host_device_t spi_host;
} epaper_config_t;

typedef struct {
    epaper_config_t config;
    spi_device_handle_t spi;
    uint8_t *frame_buffer;
    bool initialized;
} epaper_handle_t;

/**
 * @brief Sensor data display structure
 */
typedef struct {
    float temperature;
    float humidity;
    float pressure;
    uint32_t voc_index;
    uint32_t gas_resistance;
    uint8_t air_quality;  // 0=unknown, 1=good, 2=fair, 3=moderate, 4=poor, 5=very poor
    bool has_temp;
    bool has_hum;
    bool has_press;
    bool has_aq;
    bool has_gas;
    bool matter_connected;
    const char *wifi_ssid;
} epaper_sensor_data_t;

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Initialize e-paper display with configuration
 */
esp_err_t epaper_init(epaper_handle_t *handle, const epaper_config_t *config);

/**
 * @brief Get default configuration
 */
void epaper_get_default_config(epaper_config_t *config);

/**
 * @brief Deinitialize and free resources
 */
esp_err_t epaper_deinit(epaper_handle_t *handle);

/**
 * @brief Clear display to white
 */
esp_err_t epaper_clear(epaper_handle_t *handle);

/**
 * @brief Clear frame buffer (doesn't update display)
 */
void epaper_clear_buffer(epaper_handle_t *handle);

/**
 * @brief Update display with frame buffer content
 */
esp_err_t epaper_update(epaper_handle_t *handle);

/**
 * @brief Enter deep sleep mode (low power)
 */
esp_err_t epaper_sleep(epaper_handle_t *handle);

/**
 * @brief Wake from deep sleep
 */
esp_err_t epaper_wake(epaper_handle_t *handle);

/**
 * @brief Draw pixel at (x, y)
 * @param color 0=black, 1=white
 */
void epaper_draw_pixel(epaper_handle_t *handle, uint16_t x, uint16_t y, uint8_t color);

/**
 * @brief Draw character
 * @param size Font size multiplier (1=5x7, 2=10x14, etc.)
 */
void epaper_draw_char(epaper_handle_t *handle, uint16_t x, uint16_t y, char ch, uint8_t size);

/**
 * @brief Draw string
 */
void epaper_draw_string(epaper_handle_t *handle, uint16_t x, uint16_t y, const char *str, uint8_t size);

/**
 * @brief Draw horizontal line
 */
void epaper_draw_hline(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t length, uint8_t color);

/**
 * @brief Draw rectangle outline
 */
void epaper_draw_rect(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t color);

/**
 * @brief Fill rectangle
 */
void epaper_fill_rect(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t color);

/**
 * @brief Display sensor data (high-level)
 */
esp_err_t epaper_display_sensor_data(epaper_handle_t *handle, const epaper_sensor_data_t *data);

/**
 * @brief Display Matter pairing QR code
 */
esp_err_t epaper_display_pairing_qr(epaper_handle_t *handle, const char *qr_data, const char *manual_code);

#ifdef __cplusplus
}
#endif
