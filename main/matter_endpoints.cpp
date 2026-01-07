/*
 * Air Quality Matter Sensor - Matter Endpoints
 * 
 * Creates Air Quality Sensor device type with measurement clusters.
 * Uses esp-matter framework for automatic Matter protocol handling.
 */

#include <string.h>
#include "esp_log.h"
#include "esp_err.h"
#include "esp_matter.h"
#include "esp_matter_core.h"
#include "esp_matter_console.h"
#include <platform/CHIPDeviceLayer.h>
#include <platform/PlatformManager.h>

#include "app_config.h"
#include "matter_endpoints.h"
#include "sensor_manager.h"
#include "sensor_capabilities.h"
#include "matter_measurement_ranges.h"

static const char *TAG = "matter_ep";

using namespace esp_matter;
using namespace esp_matter::attribute;
using namespace esp_matter::endpoint;
using namespace esp_matter::cluster;

// Cluster IDs from Matter spec
static constexpr uint32_t CLUSTER_TEMP_MEASUREMENT = 0x0402;
static constexpr uint32_t CLUSTER_HUMIDITY_MEASUREMENT = 0x0405;
static constexpr uint32_t CLUSTER_PRESSURE_MEASUREMENT = 0x0403;
static constexpr uint32_t CLUSTER_AIR_QUALITY = 0x005B;
static constexpr uint32_t CLUSTER_CO2_CONCENTRATION = 0x040D;

// Attribute IDs
static constexpr uint32_t ATTR_MEASURED_VALUE = 0x0000;
static constexpr uint32_t ATTR_AIR_QUALITY_VAL = 0x0000;

// VOC index to Matter Air Quality enum (DRY helper)
static inline uint8_t voc_to_air_quality(uint16_t voc_index) {
    if (voc_index <= 100) return 1; // Good
    if (voc_index <= 200) return 2; // Fair
    if (voc_index <= 300) return 3; // Moderate
    if (voc_index <= 400) return 4; // Poor
    return 5; // Very Poor
}

// =============================================================================
// Context
// =============================================================================

static struct {
    node_t *node;
    endpoint_t *ep;
    uint16_t ep_id;
    bool initialized;
    bool commissioned;
} s_ctx = {0};

// Note: Callbacks registered in app_main.cpp, not here (SRP)

// =============================================================================
// Helper Functions (DRY)
// =============================================================================

/**
 * @brief Configure min/max measurement attributes for an endpoint
 * @return ESP_OK on success, error code on failure
 */
static esp_err_t configure_measurement_range(endpoint_t *ep, uint32_t cluster_id,
                                             uint32_t min_attr_id, uint32_t max_attr_id,
                                             esp_matter_attr_val_t min_val, esp_matter_attr_val_t max_val,
                                             const char *sensor_name)
{
    if (!ep) return ESP_ERR_INVALID_ARG;
    
    // Get cluster - WITH NULL CHECK
    cluster_t *clust = cluster::get(ep, cluster_id);
    if (!clust) {
        ESP_LOGE(TAG, "Failed to get cluster 0x%04lX for %s", 
                 (unsigned long)cluster_id, sensor_name);
        return ESP_FAIL;
    }
    
    // Create min attribute - WITH NULL CHECK
    if (!attribute::create(clust, min_attr_id, ATTRIBUTE_FLAG_NONE, min_val)) {
        ESP_LOGE(TAG, "Failed to create MinMeasuredValue for %s", sensor_name);
        return ESP_FAIL;
    }
    
    // Create max attribute - WITH NULL CHECK
    if (!attribute::create(clust, max_attr_id, ATTRIBUTE_FLAG_NONE, max_val)) {
        ESP_LOGE(TAG, "Failed to create MaxMeasuredValue for %s", sensor_name);
        return ESP_FAIL;
    }
    
    ESP_LOGD(TAG, "✓ Configured measurement range for %s", sensor_name);
    return ESP_OK;
}

// =============================================================================
// Public API
// =============================================================================

static struct {
    uint16_t ep_temp;
    uint16_t ep_hum;
    uint16_t ep_press;
    uint16_t ep_aq;
    uint16_t ep_co2;
    bool has_temp;
    bool has_hum;
    bool has_press;
    bool has_aq;
    bool has_co2;
} s_eps = {0};

// -----------------------------------------------------------------------------
// Thread-safe attribute update helper
// -----------------------------------------------------------------------------
// Uses PlatformMgr ScheduleWork to keep lambda small (fits CHIP lambda size limits)
// and to avoid cross-thread writes. Labels are expected to be string literals.
struct attr_update_ctx {
    uint16_t ep_id;
    uint32_t cluster_id;
    uint32_t attr_id;
    esp_matter_attr_val_t val;
    const char *label;
};

static void attr_update_work(intptr_t arg)
{
    attr_update_ctx *ctx = reinterpret_cast<attr_update_ctx *>(arg);
    if (!ctx) return;

    esp_matter_attr_val_t copy = ctx->val;  // copy to avoid issues if ctx freed mid-call
    esp_err_t inner = attribute::update(ctx->ep_id, ctx->cluster_id, ctx->attr_id, &copy);
    if (inner != ESP_OK) {
        ESP_LOGW(TAG, "Attr update failed for %s (ep=%u, cluster=0x%04lX, attr=0x%04lX): %s",
                 ctx->label, ctx->ep_id, (unsigned long)ctx->cluster_id, (unsigned long)ctx->attr_id,
                 esp_err_to_name(inner));
    }

    delete ctx;
}

static esp_err_t schedule_attr_update(uint16_t ep_id,
                                      uint32_t cluster_id,
                                      uint32_t attr_id,
                                      esp_matter_attr_val_t val,
                                      const char *label)
{
    auto *ctx = new (std::nothrow) attr_update_ctx{ep_id, cluster_id, attr_id, val, label};
    if (!ctx) {
        ESP_LOGW(TAG, "Failed to alloc ctx for %s update", label);
        return ESP_ERR_NO_MEM;
    }

    CHIP_ERROR err = chip::DeviceLayer::PlatformMgr().ScheduleWork(attr_update_work, reinterpret_cast<intptr_t>(ctx));
    if (err != CHIP_NO_ERROR) {
        ESP_LOGW(TAG, "Failed to schedule attr update for %s: 0x%08lx", label, static_cast<unsigned long>(err.AsInteger()));
        delete ctx;
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t matter_endpoints_init(node_t *node, const hardware_map_t *hw_map)
{
    if (s_ctx.initialized) return ESP_ERR_INVALID_STATE;
    if (!node || !hw_map) return ESP_ERR_INVALID_ARG;
    
    ESP_LOGI(TAG, "Creating Matter endpoints for detected hardware");
    s_ctx.node = node;
    
    uint8_t endpoint_count = 0;

    // Detect sensor capabilities using centralized function (DRY)
    sensor_capabilities_t caps = detect_sensor_capabilities(hw_map);
    ESP_LOGD(TAG, "Sensor capabilities: Temp=%d Hum=%d Press=%d AQ=%d CO2=%d",
             caps.has_temperature, caps.has_humidity, caps.has_pressure,
             caps.has_air_quality, caps.has_co2);
    
    // Validate we have at least one sensor
    if (!caps.has_temperature && !caps.has_humidity && 
        !caps.has_pressure && !caps.has_air_quality) {
        ESP_LOGE(TAG, "No sensors detected - cannot create endpoints");
        return ESP_FAIL;
    }

    // Create temperature endpoint with min/max attributes
    if (caps.has_temperature) {
        temperature_sensor::config_t t_cfg;
        endpoint_t *ep_t = temperature_sensor::create(s_ctx.node, &t_cfg, ENDPOINT_FLAG_NONE, NULL);
        if (ep_t) {
            // Configure measurement range using constants
            esp_err_t err = configure_measurement_range(
                ep_t,
                CLUSTER_TEMP_MEASUREMENT,
                chip::app::Clusters::TemperatureMeasurement::Attributes::MinMeasuredValue::Id,
                chip::app::Clusters::TemperatureMeasurement::Attributes::MaxMeasuredValue::Id,
                esp_matter_int16(TEMP_MIN_MATTER),
                esp_matter_int16(TEMP_MAX_MATTER),
                "Temperature"
            );
            
            if (err == ESP_OK) {
                s_eps.ep_temp = endpoint::get_id(ep_t);
                s_eps.has_temp = true;
                endpoint_count++;
                ESP_LOGI(TAG, "✓ Temperature endpoint created with range [%.0f, %.0f]°C",
                         TEMP_MIN_CELSIUS, TEMP_MAX_CELSIUS);
            } else {
                ESP_LOGE(TAG, "Failed to configure temperature endpoint attributes");
            }
        } else {
            ESP_LOGE(TAG, "Failed to create temperature endpoint");
        }
    }

    // Create humidity endpoint with min/max attributes
    if (caps.has_humidity) {
        humidity_sensor::config_t h_cfg;
        endpoint_t *ep_h = humidity_sensor::create(s_ctx.node, &h_cfg, ENDPOINT_FLAG_NONE, NULL);
        if (ep_h) {
            // Configure measurement range using constants
            esp_err_t err = configure_measurement_range(
                ep_h,
                CLUSTER_HUMIDITY_MEASUREMENT,
                chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MinMeasuredValue::Id,
                chip::app::Clusters::RelativeHumidityMeasurement::Attributes::MaxMeasuredValue::Id,
                esp_matter_uint16(HUMIDITY_MIN_MATTER),
                esp_matter_uint16(HUMIDITY_MAX_MATTER),
                "Humidity"
            );
            
            if (err == ESP_OK) {
                s_eps.ep_hum = endpoint::get_id(ep_h);
                s_eps.has_hum = true;
                endpoint_count++;
                ESP_LOGI(TAG, "✓ Humidity endpoint created with range [%.0f, %.0f]%%",
                         HUMIDITY_MIN_PERCENT, HUMIDITY_MAX_PERCENT);
            } else {
                ESP_LOGE(TAG, "Failed to configure humidity endpoint attributes");
            }
        } else {
            ESP_LOGE(TAG, "Failed to create humidity endpoint");
        }
    }

    // Create pressure endpoint with min/max attributes
    if (caps.has_pressure) {
        pressure_sensor::config_t p_cfg;
        endpoint_t *ep_p = pressure_sensor::create(s_ctx.node, &p_cfg, ENDPOINT_FLAG_NONE, NULL);
        if (ep_p) {
            // Configure measurement range using constants
            esp_err_t err = configure_measurement_range(
                ep_p,
                CLUSTER_PRESSURE_MEASUREMENT,
                chip::app::Clusters::PressureMeasurement::Attributes::MinMeasuredValue::Id,
                chip::app::Clusters::PressureMeasurement::Attributes::MaxMeasuredValue::Id,
                esp_matter_int16(PRESSURE_MIN_MATTER),
                esp_matter_int16(PRESSURE_MAX_MATTER),
                "Pressure"
            );
            
            if (err == ESP_OK) {
                s_eps.ep_press = endpoint::get_id(ep_p);
                s_eps.has_press = true;
                endpoint_count++;
                ESP_LOGI(TAG, "✓ Pressure endpoint created with range [%.0f, %.0f] hPa",
                         PRESSURE_MIN_HPA, PRESSURE_MAX_HPA);
            } else {
                ESP_LOGE(TAG, "Failed to configure pressure endpoint attributes");
            }
        } else {
            ESP_LOGE(TAG, "Failed to create pressure endpoint");
        }
    }

    // Create air quality endpoint (no min/max, uses enum)
    if (caps.has_air_quality) {
        air_quality_sensor::config_t aq_cfg;
        endpoint_t *ep_aq = air_quality_sensor::create(s_ctx.node, &aq_cfg, ENDPOINT_FLAG_NONE, NULL);
        if (ep_aq) {
            s_eps.ep_aq = endpoint::get_id(ep_aq);
            s_eps.has_aq = true;
            endpoint_count++;
            ESP_LOGI(TAG, "✓ Air quality endpoint created");
        } else {
            ESP_LOGE(TAG, "Failed to create air quality endpoint");
        }
    }

    // Create CO2 endpoint with min/max attributes
    if (caps.has_co2) {
        temperature_sensor::config_t co2_cfg;  // Reuse temp config as base
        endpoint_t *ep_co2 = temperature_sensor::create(s_ctx.node, &co2_cfg, ENDPOINT_FLAG_NONE, NULL);
        if (ep_co2) {
            // Configure measurement range using constants
            esp_err_t err = configure_measurement_range(
                ep_co2,
                CLUSTER_CO2_CONCENTRATION,
                chip::app::Clusters::CarbonDioxideConcentrationMeasurement::Attributes::MinMeasuredValue::Id,
                chip::app::Clusters::CarbonDioxideConcentrationMeasurement::Attributes::MaxMeasuredValue::Id,
                esp_matter_float(CO2_MIN_MATTER),
                esp_matter_float(CO2_MAX_MATTER),
                "CO2"
            );
            
            if (err == ESP_OK) {
                s_eps.ep_co2 = endpoint::get_id(ep_co2);
                s_eps.has_co2 = true;
                endpoint_count++;
                ESP_LOGI(TAG, "✓ CO2 endpoint created with range [%.0f, %.0f] ppm",
                         CO2_MIN_PPM, CO2_MAX_PPM);
            } else {
                ESP_LOGE(TAG, "Failed to configure CO2 endpoint attributes");
            }
        } else {
            ESP_LOGE(TAG, "Failed to create CO2 endpoint");
        }
    }
    
    // Final validation (already checked earlier, but defensive)
    if (endpoint_count == 0) {
        ESP_LOGE(TAG, "All endpoint creation attempts failed!");
        return ESP_FAIL;
    }
    
    s_ctx.initialized = true;
    ESP_LOGI(TAG, "Matter endpoints initialized: %d endpoints (T:%d H:%d P:%d AQ:%d CO2:%d)",
             endpoint_count, s_eps.has_temp, s_eps.has_hum, s_eps.has_press, s_eps.has_aq, s_eps.has_co2);
    return ESP_OK;
}

esp_err_t matter_endpoints_update(const sensor_data_t *data)
{
    if (!s_ctx.initialized || !data) return ESP_ERR_INVALID_STATE;
    
    esp_err_t ret = ESP_OK;
    uint8_t update_count = 0;
    uint8_t error_count = 0;
    
    // Temperature - only update if endpoint exists
    if (data->has_temperature && s_eps.has_temp) {
        int16_t temp_val = (int16_t)(data->temperature * 100.0f);
        esp_err_t err = schedule_attr_update(s_eps.ep_temp, CLUSTER_TEMP_MEASUREMENT, ATTR_MEASURED_VALUE,
                                             esp_matter_int16(temp_val), "temperature");
        if (err != ESP_OK) {
            error_count++;
            ret = err;
        } else {
            update_count++;
            ESP_LOGD(TAG, "✓ Temperature scheduled: %.1f°C (raw: %d)", data->temperature, temp_val);
        }
    }
    
    // Humidity - only update if endpoint exists
    if (data->has_humidity && s_eps.has_hum) {
        uint16_t hum_val = (uint16_t)(data->humidity * 100.0f);
        esp_err_t err = schedule_attr_update(s_eps.ep_hum, CLUSTER_HUMIDITY_MEASUREMENT, ATTR_MEASURED_VALUE,
                                             esp_matter_uint16(hum_val), "humidity");
        if (err != ESP_OK) {
            error_count++;
            ret = err;
        } else {
            update_count++;
            ESP_LOGD(TAG, "✓ Humidity scheduled: %.1f%% (raw: %u)", data->humidity, hum_val);
        }
    }
    
    // Pressure - only update if endpoint exists
    if (data->has_pressure && s_eps.has_press) {
        // Convert hPa to 0.1kPa (Matter spec expects 0.1kPa units)
        int16_t press_val = (int16_t)(data->pressure * 10.0f); // 1 hPa = 0.1 kPa
        esp_err_t err = schedule_attr_update(s_eps.ep_press, CLUSTER_PRESSURE_MEASUREMENT, ATTR_MEASURED_VALUE,
                                             esp_matter_int16(press_val), "pressure");
        if (err != ESP_OK) {
            error_count++;
            ret = err;
        } else {
            update_count++;
            ESP_LOGD(TAG, "✓ Pressure scheduled: %.1f hPa (raw: %d)", data->pressure, press_val);
        }
    }
    
    // Air Quality - only update if endpoint exists
    if (data->has_voc && s_eps.has_aq) {
        uint8_t aq_val = voc_to_air_quality(data->voc_index);
        static const char* aq_str[] = {"Unknown", "Good", "Fair", "Moderate", "Poor", "Very Poor"};
        
        esp_err_t err = schedule_attr_update(s_eps.ep_aq, CLUSTER_AIR_QUALITY, ATTR_AIR_QUALITY_VAL,
                                             esp_matter_enum8(aq_val), "air_quality");
        if (err != ESP_OK) {
            error_count++;
            ret = err;
        } else {
            update_count++;
            ESP_LOGD(TAG, "✓ Air Quality scheduled: VOC=%d, Level=%s (%d)",
                     data->voc_index, aq_str[aq_val], aq_val);
        }
    }
    
    // CO2 Concentration - only update if endpoint exists
    if (data->has_co2 && s_eps.has_co2) {
        esp_err_t err = schedule_attr_update(s_eps.ep_co2, CLUSTER_CO2_CONCENTRATION, ATTR_MEASURED_VALUE,
                                             esp_matter_float(data->co2_ppm), "co2_ppm");
        if (err != ESP_OK) {
            error_count++;
            ret = err;
        } else {
            update_count++;
            ESP_LOGD(TAG, "✓ CO2 scheduled: %.0f ppm", data->co2_ppm);
        }
    }
    
    // Summary logging (only at INFO level if there were errors)
    if (error_count > 0) {
        ESP_LOGW(TAG, "Matter attribute update summary: %d successful, %d failed", 
                 update_count, error_count);
        
        // Provide troubleshooting hints
        if (!s_ctx.commissioned) {
            ESP_LOGI(TAG, "Hint: Device not yet commissioned - attribute updates may fail until paired");
        }
    } else if (update_count > 0) {
        ESP_LOGD(TAG, "All Matter attributes updated successfully (%d)", update_count);
    }
    
    return ret;
}

void matter_endpoints_set_commissioned(bool commissioned) {
    s_ctx.commissioned = commissioned;
}