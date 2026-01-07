/**
 * @file matter_measurement_ranges.h
 * @brief Matter Sensor Measurement Ranges and Constants
 * 
 * Defines valid measurement ranges for Matter sensor attributes.
 * These values are used by controllers for UI rendering, validation,
 * and determining sensor capabilities.
 * 
 * References:
 * - Matter 1.4 Specification, Cluster Spec
 * - TemperatureMeasurement Cluster (0x0402)
 * - RelativeHumidityMeasurement Cluster (0x0405)
 * - PressureMeasurement Cluster (0x0403)
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Temperature Measurement (Cluster 0x0402)
// =============================================================================

// Temperature values are in hundredths of degrees Celsius (°C × 100)
// Range: -273.15°C to +327.67°C (int16_t)

#define TEMP_MIN_CELSIUS            -40.0f      // Realistic sensor minimum
#define TEMP_MAX_CELSIUS            125.0f      // Realistic sensor maximum
#define TEMP_ABSOLUTE_MIN_CELSIUS   -273.15f    // Absolute zero

// Converted to Matter format (hundredths of °C)
#define TEMP_MIN_MATTER             ((int16_t)(TEMP_MIN_CELSIUS * 100))      // -4000
#define TEMP_MAX_MATTER             ((int16_t)(TEMP_MAX_CELSIUS * 100))      // 12500
#define TEMP_ABSOLUTE_MIN_MATTER    ((int16_t)(TEMP_ABSOLUTE_MIN_CELSIUS * 100)) // -27315

// =============================================================================
// Relative Humidity Measurement (Cluster 0x0405)
// =============================================================================

// Humidity values are in hundredths of percent (% × 100)
// Range: 0% to 100% (uint16_t)

#define HUMIDITY_MIN_PERCENT        0.0f        // 0%
#define HUMIDITY_MAX_PERCENT        100.0f      // 100%

// Converted to Matter format (hundredths of %)
#define HUMIDITY_MIN_MATTER         ((uint16_t)(HUMIDITY_MIN_PERCENT * 100))  // 0
#define HUMIDITY_MAX_MATTER         ((uint16_t)(HUMIDITY_MAX_PERCENT * 100))  // 10000

// =============================================================================
// Pressure Measurement (Cluster 0x0403)
// =============================================================================

// Pressure values are in hectopascals (hPa)
// Typical range for barometric pressure sensors (int16_t)

#define PRESSURE_MIN_HPA            300.0f      // ~3000m altitude
#define PRESSURE_MAX_HPA            1200.0f     // ~-600m altitude (below sea level)

// Converted to Matter format (hPa as int16_t)
#define PRESSURE_MIN_MATTER         ((int16_t)PRESSURE_MIN_HPA)   // 300
#define PRESSURE_MAX_MATTER         ((int16_t)PRESSURE_MAX_HPA)   // 1200

// =============================================================================
// Air Quality Index (Cluster 0x005B)
// =============================================================================

// Air Quality enum values (0x0000 attribute)
typedef enum {
    AIR_QUALITY_UNKNOWN     = 0,
    AIR_QUALITY_GOOD        = 1,
    AIR_QUALITY_FAIR        = 2,
    AIR_QUALITY_MODERATE    = 3,
    AIR_QUALITY_POOR        = 4,
    AIR_QUALITY_VERY_POOR   = 5,
    AIR_QUALITY_EXTREMELY_POOR = 6
} matter_air_quality_t;

// VOC Index thresholds for air quality conversion
#define VOC_INDEX_GOOD_MAX          100
#define VOC_INDEX_FAIR_MAX          200
#define VOC_INDEX_MODERATE_MAX      300
#define VOC_INDEX_POOR_MAX          400
// > 400 = Very Poor, > 500 = Extremely Poor

// =============================================================================
// CO2 Concentration (Cluster 0x040D - CarbonDioxideConcentrationMeasurement)
// =============================================================================

// CO2 concentration values are in parts per million (ppm)
// Range: 0 to 1,000,000 ppm (float)
// Typical indoor range: 400-5000 ppm

#define CO2_MIN_PPM                 0.0f        // Minimum measurable
#define CO2_MAX_PPM                 40000.0f    // Maximum for typical sensors (SCD4x: 40,000 ppm)
#define CO2_GOOD_MAX_PPM            800.0f      // Good air quality threshold
#define CO2_MODERATE_MAX_PPM        1200.0f     // Moderate air quality threshold
// > 1200 ppm = Poor air quality

// Converted to Matter format (ppm as float)
#define CO2_MIN_MATTER             CO2_MIN_PPM    // 0.0
#define CO2_MAX_MATTER             CO2_MAX_PPM    // 40000.0

// =============================================================================
// PM2.5 Concentration (Cluster 0x042A - Pm25ConcentrationMeasurement)
// =============================================================================

// PM2.5 concentration values are in µg/m³
// Range: 0 to 1000 µg/m³ (float)

#define PM25_MIN_UGM3               0.0f        // Minimum measurable
#define PM25_MAX_UGM3               1000.0f     // Maximum for typical sensors
#define PM25_GOOD_MAX_UGM3          12.0f       // Good air quality threshold (EPA)
#define PM25_MODERATE_MAX_UGM3      35.5f       // Moderate air quality threshold (EPA)
// > 35.5 µg/m³ = Unhealthy for sensitive groups

// Converted to Matter format (µg/m³ as float)
#define PM25_MIN_MATTER            PM25_MIN_UGM3  // 0.0
#define PM25_MAX_MATTER            PM25_MAX_UGM3  // 1000.0

#ifdef __cplusplus
}
#endif
