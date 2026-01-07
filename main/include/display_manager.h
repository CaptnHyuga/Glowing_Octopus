/*
 * Air Quality Matter Sensor - Display Manager Header
 * 
 * High-level interface for managing the Waveshare 2.13" e-paper display.
 * Now with REAL hardware implementation (no more stubs!).
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// Update display no more than once per minute to avoid wear
#define DISPLAY_UPDATE_INTERVAL_MS  60000

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Initialize display manager with real e-paper hardware
 * @return ESP_OK on success
 */
esp_err_t display_manager_init(void);

/**
 * @brief Update display with latest sensor data
 * @param data Sensor data to display
 * @return ESP_OK on success
 */
esp_err_t display_manager_update(const sensor_data_t *data);

/**
 * @brief Show pairing QR code on display
 * @param qr_payload QR code payload
 * @param manual_code Manual pairing code
 * @return ESP_OK on success
 */
esp_err_t display_manager_show_pairing(const char *qr_payload, const char *manual_code);

/**
 * @brief Set WiFi SSID for display
 * @param ssid WiFi network name
 */
void display_manager_set_wifi_ssid(const char *ssid);

/**
 * @brief Set Matter commissioning status
 * @param commissioned True if commissioned
 */
void display_manager_set_matter_status(bool commissioned);

/**
 * @brief Put display into deep sleep (low power mode)
 * @return ESP_OK on success
 */
esp_err_t display_manager_sleep(void);

/**
 * @brief Wake display from deep sleep
 * @return ESP_OK on success
 */
esp_err_t display_manager_wake(void);

#ifdef __cplusplus
}
#endif