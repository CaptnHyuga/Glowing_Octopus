#pragma once

#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Lightweight capability view derived from hardware_map_t.
 * Keeping this small and header-only avoids drift as we add sensors.
 */
typedef struct {
    bool has_temperature;
    bool has_humidity;
    bool has_pressure;
    bool has_air_quality;
    bool has_co2;
} sensor_capabilities_t;

static inline sensor_capabilities_t detect_sensor_capabilities(const hardware_map_t *hw)
{
    sensor_capabilities_t caps = {0};
    if (!hw) {
        return caps;
    }

    caps.has_temperature = hw->sht4x.detected || hw->bmp280.detected || hw->bme280.detected ||
                           hw->bme680.detected || hw->sen66.detected;
    caps.has_humidity    = hw->sht4x.detected || hw->bme280.detected || hw->bme680.detected ||
                           hw->sen66.detected;
    caps.has_pressure    = hw->bmp280.detected || hw->bme280.detected || hw->bme680.detected;
    caps.has_air_quality = hw->sgp40.detected || hw->bme680.detected || hw->sen66.detected;
    caps.has_co2         = hw->scd4x.detected;
    return caps;
}

#ifdef __cplusplus
}
#endif
