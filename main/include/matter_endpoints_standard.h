/**
 * @file matter_endpoints_standard.h
 * @brief Standard Matter Endpoint Creation (Refactored)
 * 
 * Creates Matter sensor endpoints following SOLID, DRY, KISS, and YAGNI principles.
 * 
 * Improvements over original:
 * - DRY: Eliminated code duplication via helper functions
 * - SOLID: Single responsibility, proper error handling
 * - Constants: All magic numbers replaced with documented constants
 * - Edge Cases: Null checks, partial failure handling, validation
 * 
 * @note MinMeasuredValue/MaxMeasuredValue attributes are ESSENTIAL in Matter 1.4
 *       Used by controllers for UI rendering, validation, and capability detection
 */

#pragma once

#include <esp_matter.h>
#include "discovery.h"

#ifdef __cplusplus
extern "C" {
#endif

// Partial failure error code (if not defined in esp_err.h)
#ifndef ESP_ERR_PARTIAL_FAILURE
#define ESP_ERR_PARTIAL_FAILURE (ESP_ERR_FLASH_BASE + 100)
#endif

/* Endpoint IDs following standard Matter pattern */
#define TEMP_ENDPOINT_ID        1
#define HUMIDITY_ENDPOINT_ID    2  
#define PRESSURE_ENDPOINT_ID    3
#define AIR_QUALITY_ENDPOINT_ID 4

/**
 * @brief Create Matter endpoints following standard pattern
 * 
 * Detects sensor capabilities and creates appropriate Matter endpoints.
 * Each endpoint is configured with proper measurement range attributes.
 * 
 * Error Handling:
 * - Returns ESP_ERR_INVALID_ARG if node or hw_map is NULL
 * - Returns ESP_FAIL if no sensors detected or all endpoints fail
 * - Returns ESP_ERR_PARTIAL_FAILURE if some endpoints succeed
 * - Returns ESP_OK if all endpoints created successfully
 * 
 * @param node Matter node (must not be NULL)
 * @param hw_map Hardware detection results (must not be NULL)
 * @return ESP_OK, ESP_ERR_PARTIAL_FAILURE, ESP_FAIL, or ESP_ERR_INVALID_ARG
 */
esp_err_t create_matter_endpoints_standard(esp_matter::node_t *node, hardware_map_t *hw_map);

#ifdef __cplusplus
}
#endif