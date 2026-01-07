/*
 * Air Quality Matter Sensor - LED Status Manager
 * 
 * Controls RGB LED indicator for device status:
 * - Green: Good air quality (VOC < 100)
 * - Yellow: Moderate air quality (VOC 100-200)
 * - Red: Poor air quality (VOC > 200)
 * - White flashing: Pairing/commissioning in progress
 * - Blue: No air quality sensors detected
 * - Off: Device offline
 */

#pragma once

#include "esp_err.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// LED Status Enum
// =============================================================================

typedef enum {
    LED_STATUS_OFF = 0,              // Device not ready or offline
    LED_STATUS_COMMISSIONING,        // Flashing white - pairing mode
    LED_STATUS_NO_AQ_SENSORS,        // Solid blue - no VOC/CO2 sensors
    LED_STATUS_GOOD,                 // Solid green - good air quality
    LED_STATUS_MODERATE,             // Solid yellow - moderate air quality
    LED_STATUS_POOR,                 // Solid red - poor air quality
} led_status_t;

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Initialize LED manager and configure GPIO
 * @return ESP_OK on success
 */
esp_err_t led_manager_init(void);

/**
 * @brief Update LED status based on sensor data
 * Automatically maps VOC/CO2 readings to appropriate LED color
 * @param data Sensor data structure
 */
void led_manager_update(const sensor_data_t *data);

/**
 * @brief Set LED status manually (e.g., for commissioning)
 * @param status LED status to display
 */
void led_manager_set_status(led_status_t status);

/**
 * @brief Determine air quality level from sensor data
 * Returns LED status based on VOC/CO2 levels
 * @param data Sensor data structure
 * @return Appropriate LED status
 */
led_status_t led_manager_get_status_for_data(const sensor_data_t *data);

/**
 * @brief Check if any air quality sensors are available
 * Checks for VOC (SGP40) or CO2 (SCD40) sensors
 * @return true if at least one AQ sensor is present
 */
bool led_manager_has_aq_sensors(const hardware_map_t *hw);

#ifdef __cplusplus
}
#endif
