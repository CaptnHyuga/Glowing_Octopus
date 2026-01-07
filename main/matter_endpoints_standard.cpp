#include <esp_log.h>
#include <esp_matter.h>
#include <esp_matter_core.h>
#include <esp_matter_endpoint.h>
#include <esp_matter_cluster.h>

#include "matter_endpoints_standard.h"
#include "matter_measurement_ranges.h"
#include "discovery.h"
#include "app_priv.h"

static const char *TAG = "matter_standard";

using namespace esp_matter;
using namespace esp_matter::attribute;
using namespace esp_matter::endpoint;

// =============================================================================
// Sensor Capability Detection
// =============================================================================

/**
 * @brief Determine which sensors provide which capabilities
 */
typedef struct {
    bool has_temperature;
    bool has_humidity;
    bool has_pressure;
    bool has_air_quality;
} sensor_capabilities_t;

static sensor_capabilities_t detect_sensor_capabilities(const hardware_map_t *hw_map)
{
    sensor_capabilities_t caps = {0};
    
    if (!hw_map) {
        ESP_LOGE(TAG, "NULL hardware map provided");
        return caps;
    }
    
    // Temperature: Available from multiple sensors
    caps.has_temperature = hw_map->sht4x.detected || 
                          hw_map->bmp280.detected || 
                          hw_map->bme280.detected || 
                          hw_map->bme680.detected || 
                          hw_map->sen66.detected;
    
    // Humidity: BME series and SHT4x
    caps.has_humidity = hw_map->sht4x.detected || 
                       hw_map->bme280.detected || 
                       hw_map->bme680.detected || 
                       hw_map->sen66.detected;
    
    // Pressure: BMP/BME series
    caps.has_pressure = hw_map->bmp280.detected || 
                       hw_map->bme280.detected || 
                       hw_map->bme680.detected;
    
    // Air Quality: VOC sensors
    caps.has_air_quality = hw_map->sgp40.detected || 
                          hw_map->bme680.detected || 
                          hw_map->sen66.detected;
    
    ESP_LOGI(TAG, "Sensor capabilities: Temp=%d Hum=%d Press=%d AQ=%d",
             caps.has_temperature, caps.has_humidity, 
             caps.has_pressure, caps.has_air_quality);
    
    return caps;
}

// =============================================================================
// Endpoint Creation Helpers (DRY)
// =============================================================================

/**
 * @brief Configuration for creating a sensor endpoint with attributes
 */
typedef struct {
    const char *name;                    // Human-readable name (for logging)
    uint32_t cluster_id;                 // Matter cluster ID
    uint32_t min_attr_id;                // MinMeasuredValue attribute ID
    uint32_t max_attr_id;                // MaxMeasuredValue attribute ID
    esp_matter_val_t min_value;          // Minimum measurement value
    esp_matter_val_t max_value;          // Maximum measurement value
    endpoint_t *endpoint;                // Endpoint to configure
} endpoint_attr_config_t;

/**
 * @brief Configure measurement range attributes for an endpoint
 * 
 * @param config Attribute configuration
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t configure_measurement_attributes(const endpoint_attr_config_t *config)
{
    if (!config || !config->endpoint) {
        ESP_LOGE(TAG, "Invalid configuration for attribute setup");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Get the cluster from the endpoint - WITH NULL CHECK
    cluster_t *cluster = cluster::get(config->endpoint, config->cluster_id);
    if (!cluster) {
        ESP_LOGE(TAG, "Failed to get cluster 0x%04lX for %s endpoint", 
                 (unsigned long)config->cluster_id, config->name);
        return ESP_FAIL;
    }
    
    // Create MinMeasuredValue attribute - WITH NULL CHECK
    attribute_t *min_attr = attribute::create(cluster, config->min_attr_id, 
                                              ATTRIBUTE_FLAG_NONE, config->min_value);
    if (!min_attr) {
        ESP_LOGE(TAG, "Failed to create MinMeasuredValue attribute for %s", config->name);
        return ESP_FAIL;
    }
    
    // Create MaxMeasuredValue attribute - WITH NULL CHECK
    attribute_t *max_attr = attribute::create(cluster, config->max_attr_id, 
                                              ATTRIBUTE_FLAG_NONE, config->max_value);
    if (!max_attr) {
        ESP_LOGE(TAG, "Failed to create MaxMeasuredValue attribute for %s", config->name);
        return ESP_FAIL;
    }
    
    ESP_LOGD(TAG, "✓ Configured measurement range for %s", config->name);
    return ESP_OK;
}

/**
 * @brief Create temperature sensor endpoint with proper attributes
 * 
 * @param node Matter node
 * @param endpoint_id Endpoint ID to assign
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t create_temperature_endpoint(node_t *node, uint16_t endpoint_id)
{
    if (!node) {
        ESP_LOGE(TAG, "NULL node provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Create temperature sensor endpoint
    temperature_sensor::config_t temp_config;
    endpoint_t *endpoint = temperature_sensor::create(node, &temp_config, 
                                                     ENDPOINT_FLAG_NONE, 
                                                     (void *)(uintptr_t)endpoint_id);
    if (!endpoint) {
        ESP_LOGE(TAG, "Failed to create temperature sensor endpoint");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "✓ Temperature sensor endpoint created (ID: %d)", endpoint_id);
    
    // Configure measurement range attributes using constants
    endpoint_attr_config_t attr_config = {
        .name = "Temperature",
        .cluster_id = chip::app::Clusters::TemperatureMeasurement::Id,
        .min_attr_id = chip::app::Clusters::TemperatureMeasurement::Attributes::MinMeasuredValue::Id,
        .max_attr_id = chip::app::Clusters::TemperatureMeasurement::Attributes::MaxMeasuredValue::Id,
        .min_value = esp_matter_int16(TEMP_MIN_MATTER),
        .max_value = esp_matter_int16(TEMP_MAX_MATTER),
        .endpoint = endpoint
    };
    
    return configure_measurement_attributes(&attr_config);
}

/**
 * @brief Create humidity sensor endpoint with proper attributes
 * 
 * @param node Matter node
 * @param endpoint_id Endpoint ID to assign
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t create_humidity_endpoint(node_t *node, uint16_t endpoint_id)
{
    if (!node) {
        ESP_LOGE(TAG, "NULL node provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Create humidity sensor endpoint
    humidity_sensor::config_t humidity_config;
    endpoint_t *endpoint = humidity_sensor::create(node, &humidity_config, 
                                                   ENDPOINT_FLAG_NONE, 
                                                   (void *)(uintptr_t)endpoint_id);
    if (!endpoint) {
        ESP_LOGE(TAG, "Failed to create humidity sensor endpoint");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "✓ Humidity sensor endpoint created (ID: %d)", endpoint_id);
    
    // Configure measurement range attributes using constants
    endpoint_attr_config_t attr_config = {
        .name = "Humidity",
        .cluster_id = chip::app::Clusters::RelativeHumidityMeasurement::Id,
        .min_attr_id = chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MinMeasuredValue::Id,
        .max_attr_id = chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MaxMeasuredValue::Id,
        .min_value = esp_matter_uint16(HUMIDITY_MIN_MATTER),
        .max_value = esp_matter_uint16(HUMIDITY_MAX_MATTER),
        .endpoint = endpoint
    };
    
    return configure_measurement_attributes(&attr_config);
}

/**
 * @brief Create pressure sensor endpoint with proper attributes
 * 
 * @param node Matter node
 * @param endpoint_id Endpoint ID to assign
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t create_pressure_endpoint(node_t *node, uint16_t endpoint_id)
{
    if (!node) {
        ESP_LOGE(TAG, "NULL node provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Create pressure sensor endpoint
    pressure_sensor::config_t pressure_config;
    endpoint_t *endpoint = pressure_sensor::create(node, &pressure_config, 
                                                   ENDPOINT_FLAG_NONE, 
                                                   (void *)(uintptr_t)endpoint_id);
    if (!endpoint) {
        ESP_LOGE(TAG, "Failed to create pressure sensor endpoint");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "✓ Pressure sensor endpoint created (ID: %d)", endpoint_id);
    
    // Configure measurement range attributes using constants
    endpoint_attr_config_t attr_config = {
        .name = "Pressure",
        .cluster_id = chip::app::Clusters::PressureMeasurement::Id,
        .min_attr_id = chip::app::Clusters::PressureMeasurement::Attributes::MinMeasuredValue::Id,
        .max_attr_id = chip::app::Clusters::PressureMeasurement::Attributes::MaxMeasuredValue::Id,
        .min_value = esp_matter_int16(PRESSURE_MIN_MATTER),
        .max_value = esp_matter_int16(PRESSURE_MAX_MATTER),
        .endpoint = endpoint
    };
    
    return configure_measurement_attributes(&attr_config);
}

/**
 * @brief Create air quality sensor endpoint
 * 
 * @param node Matter node
 * @param endpoint_id Endpoint ID to assign
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t create_air_quality_endpoint(node_t *node, uint16_t endpoint_id)
{
    if (!node) {
        ESP_LOGE(TAG, "NULL node provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Create air quality sensor endpoint
    air_quality_sensor::config_t air_quality_config;
    endpoint_t *endpoint = air_quality_sensor::create(node, &air_quality_config, 
                                                      ENDPOINT_FLAG_NONE, 
                                                      (void *)(uintptr_t)endpoint_id);
    if (!endpoint) {
        ESP_LOGE(TAG, "Failed to create air quality sensor endpoint");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "✓ Air quality sensor endpoint created (ID: %d)", endpoint_id);
    
    // Air quality doesn't have min/max attributes, just the enum value
    return ESP_OK;
}

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Create Matter endpoints following standard pattern
 * 
 * This function follows SOLID principles:
 * - Single Responsibility: Each helper does one thing
 * - Open/Closed: Easy to add new sensor types
 * - DRY: No code duplication
 * 
 * @param node Matter node
 * @param hw_map Hardware detection results
 * @return ESP_OK on success, ESP_FAIL if no endpoints created
 */
esp_err_t create_matter_endpoints_standard(node_t *node, hardware_map_t *hw_map)
{
    esp_err_t err = ESP_OK;
    uint8_t endpoint_count = 0;
    uint8_t error_count = 0;
    
    // Validate inputs
    if (!node) {
        ESP_LOGE(TAG, "NULL node provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    if (!hw_map) {
        ESP_LOGE(TAG, "NULL hardware map provided");
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Creating Matter endpoints following standard pattern");
    
    // Verify root endpoint exists
    endpoint_t *root_endpoint = endpoint::get(node, 0);
    if (!root_endpoint) {
        ESP_LOGE(TAG, "Failed to get root endpoint - node not properly initialized");
        return ESP_FAIL;
    }
    
    // Detect capabilities from hardware map
    sensor_capabilities_t caps = detect_sensor_capabilities(hw_map);
    
    // Validate we have at least one sensor
    if (!caps.has_temperature && !caps.has_humidity && 
        !caps.has_pressure && !caps.has_air_quality) {
        ESP_LOGE(TAG, "No sensors detected - cannot create endpoints");
        return ESP_FAIL;
    }
    
    // Create temperature endpoint (if capability exists)
    if (caps.has_temperature) {
        err = create_temperature_endpoint(node, TEMP_ENDPOINT_ID);
        if (err == ESP_OK) {
            endpoint_count++;
        } else {
            ESP_LOGE(TAG, "Temperature endpoint creation failed");
            error_count++;
            // Continue with other endpoints instead of failing immediately
        }
    }
    
    // Create humidity endpoint (if capability exists)
    if (caps.has_humidity) {
        err = create_humidity_endpoint(node, HUMIDITY_ENDPOINT_ID);
        if (err == ESP_OK) {
            endpoint_count++;
        } else {
            ESP_LOGE(TAG, "Humidity endpoint creation failed");
            error_count++;
        }
    }
    
    // Create pressure endpoint (if capability exists)
    if (caps.has_pressure) {
        err = create_pressure_endpoint(node, PRESSURE_ENDPOINT_ID);
        if (err == ESP_OK) {
            endpoint_count++;
        } else {
            ESP_LOGE(TAG, "Pressure endpoint creation failed");
            error_count++;
        }
    }
    
    // Create air quality endpoint (if capability exists)
    if (caps.has_air_quality) {
        err = create_air_quality_endpoint(node, AIR_QUALITY_ENDPOINT_ID);
        if (err == ESP_OK) {
            endpoint_count++;
        } else {
            ESP_LOGE(TAG, "Air quality endpoint creation failed");
            error_count++;
        }
    }
    
    // Final validation
    if (endpoint_count == 0) {
        ESP_LOGE(TAG, "All endpoint creation attempts failed (%d errors)", error_count);
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Standard Matter endpoints created successfully");
    ESP_LOGI(TAG, "  Created: %d endpoints, Errors: %d", endpoint_count, error_count);
    
    return (error_count == 0) ? ESP_OK : ESP_ERR_PARTIAL_FAILURE;
}
