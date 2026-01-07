/**
 * @file discovery.h
 * @brief I2C Hardware Discovery for Air Quality Sensors
 * 
 * Header file for sensor discovery module. Detects connected
 * I2C sensors before Matter endpoint creation.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "sensor_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Scan I2C bus for connected sensors
 * 
 * Initializes I2C temporarily, probes known sensor addresses,
 * identifies Bosch sensors by chip ID, then releases the bus.
 * 
 * @param port I2C port number (I2C_NUM_0 or I2C_NUM_1)
 * @param sda GPIO number for SDA line
 * @param scl GPIO number for SCL line
 * @return hardware_map_t Structure with detected sensors
 * 
 * @note This function releases the I2C driver after scanning
 *       so that sensor libraries can initialize their own handles.
 */
hardware_map_t scan_hardware(i2c_port_t port, gpio_num_t sda, gpio_num_t scl);

/**
 * @brief Print hardware map to log
 * 
 * @param hw Pointer to hardware map structure
 */
void print_hardware_map(const hardware_map_t *hw);

#ifdef __cplusplus
}
#endif