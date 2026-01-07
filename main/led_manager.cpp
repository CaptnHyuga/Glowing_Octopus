/*
 * Air Quality Matter Sensor - LED Status Manager Implementation
 * 
 * Uses espressif/led_strip component for WS2812B RGB LED control.
 * Maps air quality levels to visual feedback.
 */

#include "led_manager.h"
#include "app_config.h"
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <driver/rmt.h>
#include "led_strip.h"

static const char *TAG = "led";

// =============================================================================
// State
// =============================================================================

typedef struct {
    led_strip_t *strip;
    bool initialized;
    led_status_t current_status;
    uint32_t flash_count;  // For flashing effect
    TaskHandle_t anim_task;
} led_state_t;

static led_state_t s_led = {0};

// =============================================================================
// Color Definitions (RGB)
// =============================================================================

static const struct {
    uint8_t r, g, b;
} color_map[] = {
    [LED_STATUS_OFF]                = {  0,   0,   0},  // Black
    [LED_STATUS_COMMISSIONING]      = {255, 255, 255},  // White (flashed)
    [LED_STATUS_NO_AQ_SENSORS]      = {  0,   0, 255},  // Blue
    [LED_STATUS_GOOD]               = {  0, 255,   0},  // Green
    [LED_STATUS_MODERATE]           = {255, 200,   0},  // Yellow
    [LED_STATUS_POOR]               = {255,   0,   0},  // Red
};

// =============================================================================
// LED Animation Task (for flashing effects)
// =============================================================================

static void led_animation_task(void *arg)
{
    while (1) {
        if (s_led.current_status == LED_STATUS_COMMISSIONING) {
            // Flash white: 500ms on, 500ms off
            s_led.flash_count++;
            if (s_led.flash_count % 2 == 0) {
                // On phase
                s_led.strip->set_pixel(s_led.strip, 0,
                    color_map[LED_STATUS_COMMISSIONING].r,
                    color_map[LED_STATUS_COMMISSIONING].g,
                    color_map[LED_STATUS_COMMISSIONING].b);
                ESP_LOGD(TAG, "Flash ON");
            } else {
                // Off phase
                s_led.strip->set_pixel(s_led.strip, 0, 0, 0, 0);
                ESP_LOGD(TAG, "Flash OFF");
            }
            s_led.strip->refresh(s_led.strip, 100);
            vTaskDelay(pdMS_TO_TICKS(500));
        } else {
            // Static color - sleep until status changes
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}

// =============================================================================
// Public API
// =============================================================================

esp_err_t led_manager_init(void)
{
    if (s_led.initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing LED manager on GPIO %d", APP_LED_GPIO);
    
    // Configure RMT channel for WS2812
    rmt_config_t rmt_cfg = RMT_DEFAULT_CONFIG_TX(APP_LED_GPIO, RMT_CHANNEL_0);
    rmt_cfg.clk_div = 2;  // High resolution for WS2812 timing
    ESP_ERROR_CHECK(rmt_config(&rmt_cfg));
    ESP_ERROR_CHECK(rmt_driver_install(rmt_cfg.channel, 0, 0));

    // LED strip configuration for WS2812B
    led_strip_config_t strip_cfg = LED_STRIP_DEFAULT_CONFIG(APP_LED_COUNT, (led_strip_dev_t)rmt_cfg.channel);
    s_led.strip = led_strip_new_rmt_ws2812(&strip_cfg);
    if (!s_led.strip) {
        ESP_LOGE(TAG, "Failed to create LED strip instance");
        return ESP_FAIL;
    }
    
    // Turn off LED initially
    s_led.strip->set_pixel(s_led.strip, 0, 0, 0, 0);
    s_led.strip->refresh(s_led.strip, 100);
    
    // Create animation task for flashing effects
    if (xTaskCreate(led_animation_task, "led_anim", 2048, NULL, 3, &s_led.anim_task) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create LED animation task");
        return ESP_FAIL;
    }
    
    s_led.initialized = true;
    s_led.current_status = LED_STATUS_OFF;
    
    ESP_LOGI(TAG, "LED manager ready");
    return ESP_OK;
}

void led_manager_set_status(led_status_t status)
{
    if (!s_led.initialized) return;
    
    s_led.current_status = status;
    
    // For non-flashing statuses, set color immediately
    if (status != LED_STATUS_COMMISSIONING) {
        s_led.strip->set_pixel(s_led.strip, 0,
            color_map[status].r,
            color_map[status].g,
            color_map[status].b);
        s_led.strip->refresh(s_led.strip, 100);
        
        const char *status_names[] = {
            "OFF", "COMMISSIONING", "NO_AQ_SENSORS",
            "GOOD", "MODERATE", "POOR"
        };
        ESP_LOGI(TAG, "LED status: %s", status < 6 ? status_names[status] : "UNKNOWN");
    } else {
        // Commissioning state will be handled by animation task
        s_led.flash_count = 0;
        ESP_LOGI(TAG, "LED status: COMMISSIONING (flashing)");
    }
}

bool led_manager_has_aq_sensors(const hardware_map_t *hw)
{
    if (!hw) return false;
    // Has air quality sensors if VOC or CO2 sensor is present
    return hw->sgp40.detected || hw->scd4x.detected;
}

led_status_t led_manager_get_status_for_data(const sensor_data_t *data)
{
    if (!data) return LED_STATUS_OFF;
    
    // Check CO2 levels first (if available)
    if (data->has_co2) {
        if (data->co2_ppm < 800) {
            return LED_STATUS_GOOD;      // < 800 ppm is excellent
        } else if (data->co2_ppm < 1200) {
            return LED_STATUS_MODERATE;  // 800-1200 ppm is acceptable
        } else {
            return LED_STATUS_POOR;      // > 1200 ppm is poor
        }
    }
    
    // Fall back to VOC levels
    if (data->has_voc) {
        if (data->voc_index < 100) {
            return LED_STATUS_GOOD;      // Good VOC
        } else if (data->voc_index < 200) {
            return LED_STATUS_MODERATE;  // Moderate VOC
        } else {
            return LED_STATUS_POOR;      // Poor VOC
        }
    }
    
    // If we get here with no AQ data, return OFF
    return LED_STATUS_OFF;
}

void led_manager_update(const sensor_data_t *data)
{
    if (!s_led.initialized || !data) return;
    
    // Don't override commissioning state unless explicitly set
    if (s_led.current_status == LED_STATUS_COMMISSIONING) {
        return;
    }
    
    // Determine status from sensor data
    led_status_t new_status = led_manager_get_status_for_data(data);
    
    // Only update if status changed
    if (new_status != s_led.current_status) {
        led_manager_set_status(new_status);
    }
}
