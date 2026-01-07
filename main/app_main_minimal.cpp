/**
 * @file app_main_minimal.cpp
 * @brief Matter Air Quality Sensor - Minimal CHIP-Compliant Implementation
 * 
 * Follows official ESP-Matter patterns (2025-2026):
 * - SDK handles QR codes, BLE advertising, commissioning automatically
 * - No manual WiFi event handlers (SDK manages connectivity)
 * - Minimal event handler (only what's truly needed)
 * - Thread-safe attribute updates via ScheduleLambda
 * 
 * YAGNI: Removed ~500 lines of unnecessary code
 * SOLID: Single responsibility - each function does one thing
 * DRY: No repeated patterns
 * KISS: Simple, readable, maintainable
 */

#include <nvs_flash.h>
#include <esp_log.h>
#include <esp_matter.h>
#include <esp_matter_endpoint.h>
#include <app/server/Server.h>
#include <app/server/CommissioningWindowManager.h>
#include <app/server/OnboardingCodesUtil.h>
#include <platform/CHIPDeviceLayer.h>
#include <platform/ConfigurationManager.h>

#include "discovery.h"
#include "sensor_manager.h"
#include "led_manager.h"
#include "matter_endpoints.h"
#include "app_config.h"

static const char *TAG = "app";

using namespace esp_matter;

// -----------------------------------------------------------------------------
// Sensor Callback - Updates Matter attributes
// -----------------------------------------------------------------------------
static void on_sensor_data(const sensor_data_t *data, void *ctx)
{
    // Matter writes are routed through the shared endpoint module so we only
    // have one place to maintain cluster wiring as new sensors arrive.
    matter_endpoints_update(data);
    
    // Update LED status based on air quality
    led_manager_update(data);
    
    // Simple logging (one line)
    ESP_LOGI(TAG, "T=%.1f°C H=%.0f%% P=%.0fhPa VOC=%d CO2=%.0fppm", 
             data->temperature, data->humidity, data->pressure,
             data->has_voc ? data->voc_index : 0,
             data->has_co2 ? data->co2_ppm : 0);
}

// -----------------------------------------------------------------------------
// Matter Callbacks (Minimal - SDK handles most things)
// -----------------------------------------------------------------------------
static esp_err_t attr_cb(attribute::callback_type_t type, uint16_t ep_id,
                         uint32_t cluster_id, uint32_t attr_id,
                         esp_matter_attr_val_t *val, void *priv)
{
    // Sensors are read-only - no action needed
    return ESP_OK;
}

static esp_err_t identify_cb(identification::callback_type_t type, uint16_t ep_id,
                             uint8_t effect_id, uint8_t effect_variant, void *priv)
{
    ESP_LOGI(TAG, "Identify: endpoint=%d", ep_id);
    return ESP_OK;
}

// Re-open commissioning window after last fabric removed
static void reopen_commissioning_if_needed()
{
    if (chip::Server::GetInstance().GetFabricTable().FabricCount() > 0) return;
    
    auto &mgr = chip::Server::GetInstance().GetCommissioningWindowManager();
    if (mgr.IsCommissioningWindowOpen()) return;
    
    ESP_LOGI(TAG, "Last fabric removed, reopening commissioning window");
    mgr.OpenBasicCommissioningWindow(chip::System::Clock::Seconds16(300));
}

static void event_cb(const chip::DeviceLayer::ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {
    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "✓ Commissioning complete");
        led_manager_set_status(LED_STATUS_OFF);  // Show normal status
        matter_endpoints_set_commissioned(true);
        break;
        
    case chip::DeviceLayer::DeviceEventType::kFailSafeTimerExpired:
        ESP_LOGW(TAG, "✗ Commissioning failed (failsafe expired)");
        led_manager_set_status(LED_STATUS_OFF);
        matter_endpoints_set_commissioned(false);
        break;
        
    case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
        reopen_commissioning_if_needed();
        matter_endpoints_set_commissioned(false);
        break;
    
    // BLE Connection Events (for debugging iPhone pairing issues)
    case chip::DeviceLayer::DeviceEventType::kCHIPoBLEConnectionEstablished:
        ESP_LOGI(TAG, ">>> BLE connection established <<<");
        break;
        
    case chip::DeviceLayer::DeviceEventType::kCHIPoBLEConnectionClosed:
        ESP_LOGI(TAG, ">>> BLE connection closed <<<");
        break;
        
    case chip::DeviceLayer::DeviceEventType::kCommissioningSessionStarted:
        ESP_LOGI(TAG, ">>> Commissioning session started <<<");
        led_manager_set_status(LED_STATUS_COMMISSIONING);  // Flash white
        break;
        
    case chip::DeviceLayer::DeviceEventType::kCommissioningSessionStopped:
        ESP_LOGI(TAG, ">>> Commissioning session stopped <<<");
        led_manager_set_status(LED_STATUS_OFF);
        break;
        
    default:
        break;
    }
}

// -----------------------------------------------------------------------------
// Device-Side Commissioning (iPhone Support)
// -----------------------------------------------------------------------------
// For iPhone-only commissioning (no HomePod/Apple TV hub):
//   1. Use BLE-only rendezvous initially (device not on WiFi yet)
//   2. iPhone provisions WiFi credentials over BLE
//   3. Device joins WiFi network
//   4. Commissioning completes over WiFi
// 
// Requirements:
//   - iOS 16.4+ for hub-less commissioning
//   - CONFIG_USE_BLE_ONLY_FOR_COMMISSIONING must be 'n' (default)
//   - CONFIG_CHIP_ENABLE_PAIRING_AUTOSTART must be 'y' (default)
// -----------------------------------------------------------------------------
static void print_commissioning_info()
{
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════════════");
    ESP_LOGI(TAG, "  Matter Air Quality Sensor - Commissioning Info");
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════════════");
    ESP_LOGI(TAG, "Mode: BLE commissioning with WiFi provisioning");
    ESP_LOGI(TAG, "iPhone Requirements: iOS 16.4+ (no hub needed)");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "iPhone Steps:");
    ESP_LOGI(TAG, "  1. Open Apple Home app");
    ESP_LOGI(TAG, "  2. Tap '+' → Add Accessory → More Options");
    ESP_LOGI(TAG, "  3. Scan QR code or enter manual code below");
    ESP_LOGI(TAG, "  4. iPhone will connect via BLE (watch for >>> markers)");
    ESP_LOGI(TAG, "  5. iPhone will provision WiFi credentials");
    ESP_LOGI(TAG, "  6. Device joins WiFi and completes commissioning");
    ESP_LOGI(TAG, "");
    
    // Print QR code with BLE-only rendezvous
    // (OnNetwork will be enabled after WiFi provisioning)
    PrintOnboardingCodes(chip::RendezvousInformationFlag::kBLE);
    
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════════════");
    ESP_LOGI(TAG, "Device is advertising via BLE - waiting for iPhone...");
    ESP_LOGI(TAG, "═══════════════════════════════════════════════════════════");
}

// -----------------------------------------------------------------------------
// Main Entry Point
// -----------------------------------------------------------------------------
extern "C" void app_main()
{
    ESP_LOGI(TAG, "Matter Air Quality Sensor");
    
    // 1. Initialize NVS
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    
    // 2. Discover hardware
    hardware_map_t hw = scan_hardware(APP_I2C_PORT, APP_I2C_SDA_PIN, APP_I2C_SCL_PIN);
    
    // 3. Create Matter node
    node::config_t node_cfg;
    node_t *node = node::create(&node_cfg, attr_cb, identify_cb);
    if (!node) {
        ESP_LOGE(TAG, "Failed to create Matter node");
        return;
    }
    
    // 4. Create endpoints for detected sensors (centralized to keep DRY as hardware grows)
    ESP_ERROR_CHECK(matter_endpoints_init(node, &hw));
    
    // 5. Start Matter (SDK handles BLE advertising and commissioning)
    ESP_ERROR_CHECK(esp_matter::start(event_cb));
    
    // Print commissioning info for iPhone pairing
    print_commissioning_info();
    
    // 6. Initialize LED manager
    if (led_manager_init() == ESP_OK) {
        // Show blue if no AQ sensors, otherwise OFF until data arrives
        if (!led_manager_has_aq_sensors(&hw)) {
            led_manager_set_status(LED_STATUS_NO_AQ_SENSORS);
            ESP_LOGW(TAG, "Warning: No air quality sensors detected (VOC/CO2)");
        } else {
            led_manager_set_status(LED_STATUS_OFF);
        }
    } else {
        ESP_LOGW(TAG, "LED manager initialization failed");
    }
    
    // 7. Initialize sensors
    sensor_manager_set_hardware_map(&hw);
    ESP_ERROR_CHECK(sensor_manager_init());
    sensor_manager_register_callback(on_sensor_data, NULL);
    
    ESP_LOGI(TAG, "Ready for commissioning");
}
