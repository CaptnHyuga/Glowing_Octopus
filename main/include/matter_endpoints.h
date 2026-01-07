/*
 * Air Quality Matter Sensor - Matter Endpoints Header
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "esp_matter.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Initialize Matter endpoints on the provided node
 * @param node Existing Matter node
 * @param hw_map Hardware map indicating which sensors are detected
 * @return ESP_OK on success
 */
esp_err_t matter_endpoints_init(esp_matter::node_t *node, const hardware_map_t *hw_map);

/**
 * @brief Update Matter attributes with sensor data
 * @param data Sensor data to report
 * @return ESP_OK on success
 */
esp_err_t matter_endpoints_update(const sensor_data_t *data);

/**
 * @brief Set commissioning status for display
 * @param commissioned True if commissioned
 */
void matter_endpoints_set_commissioned(bool commissioned);

#ifdef __cplusplus
}
#endif