#pragma once

#include <stdint.h>
#include <esp_err.h>
#include "discovery.h"

#ifdef __cplusplus
extern "C" {
#endif

/* App driver handle type */
typedef void* app_driver_handle_t;

/* Initialize sensor driver */
app_driver_handle_t app_driver_sensor_init(hardware_map_t *hw_map);

#ifdef __cplusplus
}
#endif