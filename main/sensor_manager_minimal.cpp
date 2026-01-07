/**
 * @file sensor_manager_minimal.cpp
 * @brief Minimal Sensor Manager - KISS/DRY/YAGNI compliant
 * 
 * Single responsibility: Read sensors and call callback with data.
 * No complex retry logic, priority systems, or error recovery beyond basics.
 * 
 * If a sensor fails, we simply report what we have.
 */

#include "sensor_manager.h"
#include "app_config.h"
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <stdio.h>
#include <string.h>

extern "C" {
#include "i2cdev.h"
#include "sht4x.h"
#include "bmp280.h"
#include "sgp40.h"
#include "scd4x.h"
}

static const char *TAG = "sensor";

// -----------------------------------------------------------------------------
// State
// -----------------------------------------------------------------------------
static hardware_map_t s_hw = {};
static void (*s_callback)(const sensor_data_t *, void *) = NULL;
static void *s_cb_ctx = NULL;
static TaskHandle_t s_task = NULL;
static SemaphoreHandle_t s_callback_mutex = NULL;  // FIX #1: Protect callback pointer

// Sensor handles
static sht4x_t s_sht = {};
static bmp280_t s_bmp = {};
static sgp40_t s_sgp = {};
static i2c_dev_t s_scd = {};  // SCD4x uses i2c_dev_t descriptor

// -----------------------------------------------------------------------------
// Sensor Reading (Simple - no complex retry)
// -----------------------------------------------------------------------------
static void read_sensors(sensor_data_t *data)
{
    memset(data, 0, sizeof(*data));
    
    // SHT4x - Temperature and Humidity
    if (s_hw.sht4x.detected) {
        float t, h;
        if (sht4x_measure(&s_sht, &t, &h) == ESP_OK) {
            data->temperature = t;
            data->humidity = h;
            data->has_temperature = true;
            data->has_humidity = true;
        }
    }
    
    // BMP280/BME280 - Temperature and Pressure (humidity for BME280)
    if (s_hw.bmp280.detected || s_hw.bme280.detected) {
        float t, p, h;
        if (bmp280_read_float(&s_bmp, &t, &p, &h) == ESP_OK) {
            // Use BMP temp only if no SHT4x
            if (!data->has_temperature) {
                data->temperature = t;
                data->has_temperature = true;
            }
            data->pressure = p / 100.0f;  // Pa to hPa
            data->has_pressure = true;
            
            // BME280 has humidity
            if (s_hw.bme280.detected && !data->has_humidity) {
                data->humidity = h;
                data->has_humidity = true;
            }
        }
    }
    
    // SGP40 - VOC Index (FIX #4: Only if we have proper compensation data)
    if (s_hw.sgp40.detected && data->has_temperature && data->has_humidity) {
        int32_t voc;
        if (sgp40_measure_voc(&s_sgp, data->humidity, data->temperature, &voc) == ESP_OK) {
            data->voc_index = (uint16_t)voc;
            data->has_voc = true;
        }
    }
    
    // SCD40/SCD41 - CO2 Equivalent (NEW: SCD40 support)
    if (s_hw.scd4x.detected) {
        uint16_t co2_ppm;
        if (scd4x_read_measurement(&s_scd, &co2_ppm, NULL, NULL) == ESP_OK) {
            data->co2_ppm = (float)co2_ppm;
            data->has_co2 = true;
        }
    }
}

// -----------------------------------------------------------------------------
// Sensor Task
// -----------------------------------------------------------------------------
static void sensor_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    int64_t cycle_start = 0;
    
    while (1) {
        cycle_start = esp_timer_get_time();
        
        sensor_data_t data;
        read_sensors(&data);
        
        // FIX #1: Safely call callback with mutex protection
        if (xSemaphoreTake(s_callback_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (s_callback) {
                s_callback(&data, s_cb_ctx);
            }
            xSemaphoreGive(s_callback_mutex);
        } else {
            ESP_LOGW(TAG, "Failed to acquire callback mutex - callback skipped");  // FIX #3: Log silent data loss
        }
        
        // FIX #10: Account for actual read time in polling interval
        int64_t cycle_time_ms = (esp_timer_get_time() - cycle_start) / 1000;
        if (cycle_time_ms > (SENSOR_POLL_INTERVAL_MS / 2)) {
            ESP_LOGW(TAG, "Sensor cycle took %lld ms (>50%% of interval)", cycle_time_ms);
        }
        
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_POLL_INTERVAL_MS));
    }
}

// -----------------------------------------------------------------------------
// Initialization
// -----------------------------------------------------------------------------
static bool init_sht4x(void)
{
    memset(&s_sht, 0, sizeof(s_sht));
    s_sht.i2c_dev.port = APP_I2C_PORT;
    s_sht.i2c_dev.addr = 0x44;
    s_sht.i2c_dev.cfg.scl_io_num = APP_I2C_SCL_PIN;
    s_sht.i2c_dev.cfg.sda_io_num = APP_I2C_SDA_PIN;
    s_sht.i2c_dev.cfg.master.clk_speed = 400000;
    
    return i2c_dev_create_mutex(&s_sht.i2c_dev) == ESP_OK;
}

static bool init_bmp280(void)
{
    memset(&s_bmp, 0, sizeof(s_bmp));
    s_bmp.i2c_dev.port = APP_I2C_PORT;
    s_bmp.i2c_dev.addr = s_hw.bmp280.i2c_addr ? s_hw.bmp280.i2c_addr : 
                         s_hw.bme280.i2c_addr ? s_hw.bme280.i2c_addr : 0x76;
    s_bmp.i2c_dev.cfg.scl_io_num = APP_I2C_SCL_PIN;
    s_bmp.i2c_dev.cfg.sda_io_num = APP_I2C_SDA_PIN;
    s_bmp.i2c_dev.cfg.master.clk_speed = 1000000;
    
    if (i2c_dev_create_mutex(&s_bmp.i2c_dev) != ESP_OK) return false;
    
    bmp280_params_t params;
    bmp280_init_default_params(&params);
    params.mode = BMP280_MODE_NORMAL;
    
    return bmp280_init(&s_bmp, &params) == ESP_OK;
}

static bool init_sgp40(void)
{
    memset(&s_sgp, 0, sizeof(s_sgp));
    s_sgp.i2c_dev.port = APP_I2C_PORT;
    s_sgp.i2c_dev.addr = 0x59;
    s_sgp.i2c_dev.cfg.scl_io_num = APP_I2C_SCL_PIN;
    s_sgp.i2c_dev.cfg.sda_io_num = APP_I2C_SDA_PIN;
    s_sgp.i2c_dev.cfg.master.clk_speed = 400000;
    
    if (i2c_dev_create_mutex(&s_sgp.i2c_dev) != ESP_OK) return false;
    return sgp40_init(&s_sgp) == ESP_OK;
}

static bool init_scd40(void)
{
    if (!s_hw.scd4x.detected) return false;
    
    memset(&s_scd, 0, sizeof(s_scd));
    // Initialize device descriptor (sets address and pins)
    if (scd4x_init_desc(&s_scd, APP_I2C_PORT, APP_I2C_SDA_PIN, APP_I2C_SCL_PIN) != ESP_OK) {
        ESP_LOGW(TAG, "SCD4x init desc failed");
        return false;
    }

    // Start continuous measurement mode
    if (scd4x_start_periodic_measurement(&s_scd) != ESP_OK) {
        ESP_LOGW(TAG, "SCD4x measurement startup failed");
        return false;
    }
    
    // Wait for first measurement (data ready after ~1 second in periodic mode)
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    return true;
}

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------
void sensor_manager_set_hardware_map(const hardware_map_t *hw)
{
    if (hw) s_hw = *hw;
}

const hardware_map_t* sensor_manager_get_hardware_map(void)
{
    return &s_hw;
}

esp_err_t sensor_manager_init(void)
{
    // Initialize I2C
    ESP_ERROR_CHECK(i2cdev_init());
    
    // FIX #1: Create mutex for callback protection
    s_callback_mutex = xSemaphoreCreateMutex();
    if (s_callback_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create callback mutex");
        return ESP_FAIL;
    }
    
    // Initialize detected sensors
    if (s_hw.sht4x.detected) {
        if (init_sht4x()) {
            ESP_LOGI(TAG, "SHT4x ready");
        }
    }
    
    if (s_hw.bmp280.detected || s_hw.bme280.detected) {
        if (init_bmp280()) {
            ESP_LOGI(TAG, "%s ready", s_hw.bme280.detected ? "BME280" : "BMP280");
        }
    }
    
    if (s_hw.sgp40.detected) {
        if (init_sgp40()) {
            ESP_LOGI(TAG, "SGP40 ready");
        }
    }
    
    if (s_hw.scd4x.detected) {
        if (init_scd40()) {
            ESP_LOGI(TAG, "SCD40 ready");
        } else {
            ESP_LOGW(TAG, "SCD40 initialization failed");
        }
    }
    
    // Start sensor task
    if (xTaskCreate(sensor_task, "sensor", 4096, NULL, 5, &s_task) != pdPASS) {
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "Sensor manager started");
    return ESP_OK;
}

void sensor_manager_register_callback(void (*cb)(const sensor_data_t *, void *), void *ctx)
{
    // FIX #1: Protect callback pointer update with mutex
    if (xSemaphoreTake(s_callback_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        s_callback = cb;
        s_cb_ctx = ctx;
        xSemaphoreGive(s_callback_mutex);
        ESP_LOGD(TAG, "Callback registered");
    } else {
        ESP_LOGW(TAG, "Failed to register callback - mutex timeout");
    }
}

esp_err_t sensor_manager_read_sensors(sensor_data_t *data)
{
    if (!data) return ESP_ERR_INVALID_ARG;
    read_sensors(data);
    return ESP_OK;
}

const char* sensor_manager_get_status_string(void)
{
    static char status[64];
    snprintf(status, sizeof(status), "T:%s H:%s P:%s V:%s",
             s_hw.sht4x.detected || s_hw.bmp280.detected ? "OK" : "--",
             s_hw.sht4x.detected || s_hw.bme280.detected ? "OK" : "--",
             s_hw.bmp280.detected || s_hw.bme280.detected ? "OK" : "--",
             s_hw.sgp40.detected ? "OK" : "--");
    return status;
}
