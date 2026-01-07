/**
 * @file discovery.c
 * @brief I2C Hardware Discovery for Air Quality Sensors
 * 
 * Scans the I2C bus to detect connected sensors before initializing
 * Matter endpoints. Uses ESP-IDF 5.x I2C Master driver API.
 * 
 * Supported Sensors:
 * - SHT4x (0x44) - Temperature & Humidity
 * - SGP40 (0x59) - VOC Air Quality
 * - BMP280 (0x76/0x77, ID 0x58) - Pressure & Temperature
 * - BME280 (0x76/0x77, ID 0x60) - Pressure, Temperature & Humidity
 * - BME680 (0x76/0x77, ID 0x61) - Pressure, Temperature, Humidity & Gas
 * - SEN66 (0x6B) - PM2.5, Temperature, Humidity
 */

#include "discovery.h"
#include "esp_log.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "DISCOVERY";

// I2C Discovery timeout in milliseconds
#define I2C_PROBE_TIMEOUT_MS    50
#define I2C_READ_TIMEOUT_MS     100

// Known sensor addresses
#define ADDR_SHT4X      0x44
#define ADDR_SGP40      0x59
#define ADDR_SCD4X      0x62  // SCD40/SCD41 CO2 sensor
#define ADDR_BMx_0      0x76
#define ADDR_BMx_1      0x77
#define ADDR_SEN66      0x6B

// Chip ID register for Bosch sensors
#define REG_CHIP_ID     0xD0

// Chip ID values
#define CHIP_ID_BMP280  0x58
#define CHIP_ID_BME280  0x60
#define CHIP_ID_BME680  0x61

/**
 * @brief Probe an I2C address to check if device is present
 */
static bool i2c_probe_device(i2c_master_bus_handle_t bus, uint8_t addr)
{
    esp_err_t ret = i2c_master_probe(bus, addr, I2C_PROBE_TIMEOUT_MS);
    return (ret == ESP_OK);
}

/**
 * @brief Read a register from an I2C device
 */
static esp_err_t i2c_read_register(i2c_master_bus_handle_t bus, uint8_t addr, 
                                   uint8_t reg, uint8_t *data)
{
    // Create temporary device handle for reading
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 100000,
    };
    
    i2c_master_dev_handle_t dev_handle;
    esp_err_t ret = i2c_master_bus_add_device(bus, &dev_cfg, &dev_handle);
    if (ret != ESP_OK) {
        return ret;
    }
    
    // Write register address, then read data
    ret = i2c_master_transmit_receive(dev_handle, &reg, 1, data, 1, I2C_READ_TIMEOUT_MS);
    
    i2c_master_bus_rm_device(dev_handle);
    return ret;
}

/**
 * @brief Identify Bosch sensor type by reading chip ID
 */
static void identify_bosch_sensor(i2c_master_bus_handle_t bus, uint8_t addr, 
                                  hardware_map_t *hw)
{
    uint8_t chip_id = 0;
    
    if (i2c_read_register(bus, addr, REG_CHIP_ID, &chip_id) == ESP_OK) {
        ESP_LOGI(TAG, "  -> Device at 0x%02X: Chip ID = 0x%02X", addr, chip_id);
        
        switch (chip_id) {
            case CHIP_ID_BMP280:
                hw->bmp280.detected = true;
                hw->bmp280.i2c_addr = addr;
                hw->bmp280.status = SENSOR_STATUS_READY;
                ESP_LOGI(TAG, "     Identified: BMP280 (Pressure + Temp)");
                break;
                
            case CHIP_ID_BME280:
                hw->bme280.detected = true;
                hw->bme280.i2c_addr = addr;
                hw->bme280.status = SENSOR_STATUS_READY;
                ESP_LOGI(TAG, "     Identified: BME280 (Pressure + Temp + Humidity)");
                break;
                
            case CHIP_ID_BME680:
                hw->bme680.detected = true;
                hw->bme680.i2c_addr = addr;
                hw->bme680.status = SENSOR_STATUS_READY;
                ESP_LOGI(TAG, "     Identified: BME680 (Pressure + Temp + Humidity + Gas)");
                break;
                
            default:
                ESP_LOGW(TAG, "     Unknown Bosch sensor (ID: 0x%02X)", chip_id);
                break;
        }
    } else {
        ESP_LOGW(TAG, "  -> Failed to read chip ID at 0x%02X", addr);
    }
}

hardware_map_t scan_hardware(i2c_port_t port, gpio_num_t sda, gpio_num_t scl)
{
    hardware_map_t hw = {0};
    
    // Initialize sensor info
    hw.sht4x.name = "SHT4x";
    hw.sht4x.i2c_addr = ADDR_SHT4X;
    hw.sgp40.name = "SGP40";
    hw.sgp40.i2c_addr = ADDR_SGP40;
    hw.scd4x.name = "SCD40";
    hw.scd4x.i2c_addr = ADDR_SCD4X;
    hw.bmp280.name = "BMP280";
    hw.bme280.name = "BME280";
    hw.bme680.name = "BME680";
    hw.sen66.name = "SEN66";
    hw.sen66.i2c_addr = ADDR_SEN66;
    
    ESP_LOGI(TAG, "=== I2C Hardware Discovery ===");
    ESP_LOGI(TAG, "Port: %d, SDA: GPIO%d, SCL: GPIO%d", port, sda, scl);
    
    // Configure I2C master bus (ESP-IDF 5.x API)
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = port,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    bus_cfg.flags.enable_internal_pullup = true;

    i2c_master_bus_handle_t bus_handle;
    esp_err_t ret = i2c_new_master_bus(&bus_cfg, &bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize I2C bus: %s", esp_err_to_name(ret));
        return hw;
    }
    
    ESP_LOGI(TAG, "Scanning for sensors...");
    
    // Scan SHT4x (0x44)
    ESP_LOGI(TAG, "Checking SHT4x at 0x%02X...", ADDR_SHT4X);
    if (i2c_probe_device(bus_handle, ADDR_SHT4X)) {
        hw.sht4x.detected = true;
        hw.sht4x.status = SENSOR_STATUS_READY;
        ESP_LOGI(TAG, "  -> Found SHT4x (Temperature + Humidity)");
    }
    
    // Scan SGP40 (0x59)
    ESP_LOGI(TAG, "Checking SGP40 at 0x%02X...", ADDR_SGP40);
    if (i2c_probe_device(bus_handle, ADDR_SGP40)) {
        hw.sgp40.detected = true;
        hw.sgp40.status = SENSOR_STATUS_READY;
        ESP_LOGI(TAG, "  -> Found SGP40 (VOC Air Quality)");
    }
    
    // Scan SCD4x (0x62)
    ESP_LOGI(TAG, "Checking SCD40 at 0x%02X...", ADDR_SCD4X);
    if (i2c_probe_device(bus_handle, ADDR_SCD4X)) {
        hw.scd4x.detected = true;
        hw.scd4x.status = SENSOR_STATUS_READY;
        ESP_LOGI(TAG, "  -> Found SCD40 (CO2 Air Quality)");
    }
    
    // Scan SEN66 (0x6B)
    ESP_LOGI(TAG, "Checking SEN66 at 0x%02X...", ADDR_SEN66);
    if (i2c_probe_device(bus_handle, ADDR_SEN66)) {
        hw.sen66.detected = true;
        hw.sen66.status = SENSOR_STATUS_READY;
        ESP_LOGI(TAG, "  -> Found SEN66 (PM2.5 + Temp + Humidity)");
    }
    
    // Scan Bosch sensors at 0x76
    ESP_LOGI(TAG, "Checking Bosch sensor at 0x%02X...", ADDR_BMx_0);
    if (i2c_probe_device(bus_handle, ADDR_BMx_0)) {
        identify_bosch_sensor(bus_handle, ADDR_BMx_0, &hw);
    } else {
        ESP_LOGW(TAG, "No response at 0x%02X", ADDR_BMx_0);
    }
    
    // Scan Bosch sensors at 0x77
    ESP_LOGI(TAG, "Checking Bosch sensor at 0x%02X...", ADDR_BMx_1);
    if (i2c_probe_device(bus_handle, ADDR_BMx_1)) {
        identify_bosch_sensor(bus_handle, ADDR_BMx_1, &hw);
    } else {
        ESP_LOGW(TAG, "No response at 0x%02X", ADDR_BMx_1);
    }

    // If Bosch sensors not found, perform a raw I2C address scan to help debug wiring/address
    if (!hw.bmp280.detected && !hw.bme280.detected && !hw.bme680.detected) {
        ESP_LOGW(TAG, "Bosch sensors not found on standard addresses - performing full I2C probe...");
        for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
            if (i2c_probe_device(bus_handle, addr)) {
                ESP_LOGI(TAG, "  -> Device responded at 0x%02X", addr);
            }
        }
        ESP_LOGW(TAG, "Full I2C probe complete. Verify wiring, pull-ups, and sensor power.");
    }
    
    // Clean up - delete the bus handle
    // Note: The sensor libraries will create their own bus, so we release this one
    i2c_del_master_bus(bus_handle);
    
    // Summary
    int sensor_count = (hw.sht4x.detected + hw.sgp40.detected + hw.scd4x.detected + 
                        hw.sen66.detected + hw.bmp280.detected + hw.bme280.detected + hw.bme680.detected);
    ESP_LOGI(TAG, "=== Discovery: %d sensor(s) found ===", sensor_count);
    ESP_LOGI(TAG, "SHT4x:%s SGP40:%s SCD40:%s SEN66:%s BMP280:%s BME280:%s BME680:%s",
             hw.sht4x.detected ? "Y" : "N", hw.sgp40.detected ? "Y" : "N",
             hw.scd4x.detected ? "Y" : "N", hw.sen66.detected ? "Y" : "N",
             hw.bmp280.detected ? "Y" : "N", hw.bme280.detected ? "Y" : "N",
             hw.bme680.detected ? "Y" : "N");
    
    return hw;
}

void print_hardware_map(const hardware_map_t *hw)
{
    if (!hw) return;
    ESP_LOGI(TAG, "Hardware: SHT4x=%d SGP40=%d SCD40=%d SEN66=%d BMP280=%d(0x%02X) BME280=%d(0x%02X) BME680=%d(0x%02X)",
             hw->sht4x.detected, hw->sgp40.detected, hw->scd4x.detected, hw->sen66.detected,
             hw->bmp280.detected, hw->bmp280.i2c_addr,
             hw->bme280.detected, hw->bme280.i2c_addr,
             hw->bme680.detected, hw->bme680.i2c_addr);
}