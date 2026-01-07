/*
 * Air Quality Matter Sensor - Intelligent Sensor Manager Header
 * 
 * Provides true sensor fusion with priority-based selection and fallback logic.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Initialize sensor manager with intelligent fusion
 * 
 * Performs hardware detection, initializes all discovered sensors, and starts
 * the sensor fusion task that implements priority-based reading with fallback.
 * 
 * @return ESP_OK on success
 */
esp_err_t sensor_manager_init(void);

/**
 * @brief Supply hardware discovery results to the sensor manager
 * @param hw Hardware map obtained from discovery
 */
void sensor_manager_set_hardware_map(const hardware_map_t *hw);

/**
 * @brief Get hardware detection results
 * @return Pointer to hardware map
 */
const hardware_map_t* sensor_manager_get_hardware_map(void);

/**
 * @brief Read latest fused sensor data
 * 
 * Returns the most recent sensor reading from the fusion task.
 * Data is updated approximately every SENSOR_POLL_INTERVAL_MS (default 5s).
 * 
 * @param data Output data structure
 * @return ESP_OK on success, ESP_ERR_INVALID_ARG if data is NULL
 */
esp_err_t sensor_manager_read_sensors(sensor_data_t *data);

/**
 * @brief Get human-readable sensor status string for logging/display
 * @return Static status string (do not free)
 */
const char* sensor_manager_get_status_string(void);

/**
 * @brief Register callback for sensor data updates
 * 
 * Callback is invoked from sensor task context approximately every 5 seconds
 * with newly fused sensor data.
 * 
 * @param callback Callback function
 * @param user_data User data for callback
 */
void sensor_manager_register_callback(void (*callback)(const sensor_data_t *data, void *user_data), void *user_data);

#ifdef __cplusplus
}
#endif