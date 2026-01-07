/*
 * Air Quality Matter Sensor - Unified Sensor Data Types
 * 
 * Consistent data structures used across all modules for sensor readings,
 * hardware configuration, and device status.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Sensor Data Structures
// =============================================================================

/**
 * @brief Unified sensor data structure - PRIMARY data structure used everywhere
 * 
 * This structure combines readings from all available sensors with intelligent
 * priority-based selection (e.g., SHT4x temperature preferred over BMP280).
 * All application modules MUST use this structure for consistency.
 */
typedef struct {
    // Primary environmental readings (from best available source)
    float temperature;          // Celsius (Priority: SHT4x > BME280 > BME680 > BMP280)
    float humidity;             // % RH (Priority: SHT4x > BME280 > BME680)
    float pressure;             // hPa (Priority: BME280 > BME680 > BMP280)
    
    // Air quality readings
    uint16_t voc_index;         // VOC index 0-500 (SGP40, compensated with temp/humidity)
    uint16_t nox_index;         // NOx index 0-500 (SEN66)
    uint32_t gas_resistance;    // Gas resistance in Ohms (BME680)
    float co2_ppm;              // CO2 equivalent in ppm
    
    // Particulate matter (SEN66)
    float pm1_0;                // PM1.0 in µg/m³
    float pm2_5;                // PM2.5 in µg/m³
    float pm4_0;                // PM4.0 in µg/m³
    float pm10;                 // PM10 in µg/m³
    
    // Data validity flags - check before using values
    bool has_temperature;
    bool has_humidity;
    bool has_pressure;
    bool has_voc;
    bool has_nox;
    bool has_co2;
    bool has_pm;
    bool has_gas;              // BME680 gas resistance available
    
    // Metadata
    int64_t timestamp_ms;       // Timestamp of reading
    uint32_t read_count;        // Number of successful reads (for diagnostics)
} combined_sensor_data_t;

// Type alias for backwards compatibility and simplicity
typedef combined_sensor_data_t sensor_data_t;

/**
 * @brief Sensor status enumeration
 */
typedef enum {
    SENSOR_STATUS_NOT_PRESENT = 0,
    SENSOR_STATUS_INITIALIZING,
    SENSOR_STATUS_READY,
    SENSOR_STATUS_ERROR,
    SENSOR_STATUS_WARMING_UP,
} sensor_status_t;

/**
 * @brief Individual sensor information
 */
typedef struct {
    const char *name;
    sensor_status_t status;
    uint8_t i2c_addr;
    bool detected;
} sensor_info_t;

/**
 * @brief Hardware detection result - unified across all modules
 */
typedef struct {
    sensor_info_t sht4x;        // High accuracy temperature/humidity
    sensor_info_t sgp40;        // VOC sensor
    sensor_info_t bmp280;       // Pressure/temperature
    sensor_info_t bme280;       // Pressure/temperature/humidity
    sensor_info_t bme680;       // Pressure/temperature/humidity/gas
    sensor_info_t sen66;        // Particulate matter sensor
    sensor_info_t scd4x;        // CO2 sensor (SCD40/SCD41)
    bool has_display;           // E-paper display detected
    int i2c_bus_speed;          // Actual I2C speed (for diagnostics)
} hardware_map_t;

#ifdef __cplusplus
}
#endif