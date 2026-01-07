/*
 * Air Quality Matter Sensor - Display Manager Implementation
 * 
 * Manages Waveshare 2.13" V2 e-paper display with sensor data visualization.
 * Now with REAL hardware implementation (integrated from New folder 3).
 */

#include <string.h>
#include <math.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_err.h"

#include "app_config.h"
#include "display_manager.h"
#include "epaper_display.h"

static const char *TAG = "display";

// =============================================================================
// Private Data
// =============================================================================

static struct {
    bool initialized;
    int64_t last_update_ms;
    char wifi_ssid[33];
    bool matter_commissioned;
    epaper_handle_t epaper;
    sensor_data_t last_displayed_data;  // Track last displayed data
} s_display = {0};

#define TEMP_CHANGE_THRESHOLD 0.5f   // °C
#define HUM_CHANGE_THRESHOLD 2.0f    // %
#define PRESS_CHANGE_THRESHOLD 1.0f  // hPa
#define VOC_CHANGE_THRESHOLD 10      // index points

// =============================================================================
// Helper Functions
// =============================================================================

static bool sensor_data_changed(const sensor_data_t *new_data) {
    const sensor_data_t *old = &s_display.last_displayed_data;
    
    // First update or new sensor type available always triggers refresh
    if ((!old->has_temperature && new_data->has_temperature) ||
        (!old->has_humidity && new_data->has_humidity) ||
        (!old->has_pressure && new_data->has_pressure) ||
        (!old->has_voc && new_data->has_voc)) {
        return true;
    }
    
    // Check significant changes
    if (new_data->has_temperature && old->has_temperature &&
        fabsf(new_data->temperature - old->temperature) >= TEMP_CHANGE_THRESHOLD) {
        return true;
    }
    if (new_data->has_humidity && old->has_humidity &&
        fabsf(new_data->humidity - old->humidity) >= HUM_CHANGE_THRESHOLD) {
        return true;
    }
    if (new_data->has_pressure && old->has_pressure &&
        fabsf(new_data->pressure - old->pressure) >= PRESS_CHANGE_THRESHOLD) {
        return true;
    }
    if (new_data->has_voc && old->has_voc &&
        abs(new_data->voc_index - old->voc_index) >= VOC_CHANGE_THRESHOLD) {
        return true;
    }
    
    return false;
}

// =============================================================================
// Public API
// =============================================================================

esp_err_t display_manager_init(void) {
    if (s_display.initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing e-paper display manager...");
    
    // Configure e-paper display
    epaper_config_t config;
    epaper_get_default_config(&config);
    
    esp_err_t ret = epaper_init(&s_display.epaper, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize e-paper: %s", esp_err_to_name(ret));
        return ret;
    }
    
    s_display.initialized = true;
    memset(&s_display.last_displayed_data, 0, sizeof(s_display.last_displayed_data));
    
    // Show initial message
    epaper_clear_buffer(&s_display.epaper);
    epaper_draw_string(&s_display.epaper, 10, 10, "Air Quality Sensor", 2);
    epaper_draw_hline(&s_display.epaper, 0, 30, EPAPER_WIDTH, 0);
    epaper_draw_string(&s_display.epaper, 10, 40, "Initializing...", 1);
    epaper_draw_string(&s_display.epaper, 10, 60, "Detecting sensors", 1);
    epaper_update(&s_display.epaper);
    
    ESP_LOGI(TAG, "✓ Display manager initialized with real hardware");
    return ESP_OK;
}

esp_err_t display_manager_update(const sensor_data_t *data) {
    if (!s_display.initialized || !data) return ESP_ERR_INVALID_STATE;
    
    int64_t now = esp_timer_get_time() / 1000;
    if (now - s_display.last_update_ms < DISPLAY_UPDATE_INTERVAL_MS) {
        return ESP_OK; // Too soon, avoid flicker
    }
    
    // Check if data changed significantly (optimization)
    if (!sensor_data_changed(data)) {
        ESP_LOGD(TAG, "Sensor data unchanged, skipping display refresh (power save)");
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Significant data change detected, updating display");
    s_display.last_update_ms = now;
    
    // Convert sensor_data_t to epaper_sensor_data_t
    auto voc_to_aq = [](uint16_t voc) -> uint8_t {
        if (voc <= 100) return 1;
        if (voc <= 200) return 2;
        if (voc <= 300) return 3;
        if (voc <= 400) return 4;
        return 5;
    };
    uint8_t aq_level = data->has_voc ? voc_to_aq(data->voc_index) : (uint8_t)0;
    
    epaper_sensor_data_t disp_data = {
        .temperature = data->temperature,
        .humidity = data->humidity,
        .pressure = data->pressure,
        .voc_index = data->voc_index,
        .gas_resistance = data->gas_resistance,
        .air_quality = aq_level,
        .has_temp = data->has_temperature,
        .has_hum = data->has_humidity,
        .has_press = data->has_pressure,
        .has_aq = data->has_voc,
        .has_gas = data->has_gas,
        .matter_connected = s_display.matter_commissioned,
        .wifi_ssid = s_display.wifi_ssid[0] ? s_display.wifi_ssid : NULL
    };
    
    esp_err_t ret = epaper_display_sensor_data(&s_display.epaper, &disp_data);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Display update failed: %s", esp_err_to_name(ret));
    } else {
        // Save displayed data for next comparison
        s_display.last_displayed_data = *data;
    }
    
    return ret;
}

esp_err_t display_manager_show_pairing(const char *qr_payload, const char *manual_code) {
    if (!s_display.initialized) return ESP_ERR_INVALID_STATE;
    
    ESP_LOGI(TAG, "Displaying Matter pairing information");
    return epaper_display_pairing_qr(&s_display.epaper, qr_payload, manual_code);
}

void display_manager_set_wifi_ssid(const char *ssid) {
    if (ssid) {
        strncpy(s_display.wifi_ssid, ssid, sizeof(s_display.wifi_ssid) - 1);
        s_display.wifi_ssid[sizeof(s_display.wifi_ssid) - 1] = '\0';
        ESP_LOGD(TAG, "WiFi SSID set: %s", s_display.wifi_ssid);
    }
}

void display_manager_set_matter_status(bool commissioned) {
    s_display.matter_commissioned = commissioned;
    ESP_LOGD(TAG, "Matter status set: %s", commissioned ? "Commissioned" : "Not commissioned");
}

esp_err_t display_manager_sleep(void) {
    if (!s_display.initialized) return ESP_ERR_INVALID_STATE;
    
    ESP_LOGI(TAG, "Putting display to sleep");
    return epaper_sleep(&s_display.epaper);
}

esp_err_t display_manager_wake(void) {
    if (!s_display.initialized) return ESP_ERR_INVALID_STATE;
    
    ESP_LOGI(TAG, "Waking display from sleep");
    return epaper_wake(&s_display.epaper);
}