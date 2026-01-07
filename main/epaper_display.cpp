/**
 * @file epaper_display.cpp
 * @brief Waveshare 2.13" V2 E-Paper Display Driver Implementation
 * 
 * SSD1680 controller driver with basic graphics primitives
 * and sensor data display functions for Matter air quality sensor.
 */

#include "epaper_display.h"
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "EPAPER";

// =============================================================================
// SSD1680 Commands
// =============================================================================
#define CMD_DRIVER_OUTPUT_CONTROL       0x01
#define CMD_GATE_DRIVING_VOLTAGE        0x03
#define CMD_SOURCE_DRIVING_VOLTAGE      0x04
#define CMD_DEEP_SLEEP_MODE             0x10
#define CMD_DATA_ENTRY_MODE             0x11
#define CMD_SW_RESET                    0x12
#define CMD_TEMPERATURE_SENSOR_CTRL     0x18
#define CMD_MASTER_ACTIVATION           0x20
#define CMD_DISPLAY_UPDATE_CTRL_1       0x21
#define CMD_DISPLAY_UPDATE_CTRL_2       0x22
#define CMD_WRITE_RAM_BW                0x24
#define CMD_WRITE_RAM_RED               0x26
#define CMD_VCOM_SENSE                  0x28
#define CMD_VCOM_SENSE_DURATION         0x29
#define CMD_PROGRAM_VCOM_OTP            0x2A
#define CMD_WRITE_VCOM_REGISTER         0x2C
#define CMD_OTP_REGISTER_READ           0x2D
#define CMD_READ_USER_ID                0x2E
#define CMD_SET_RAM_X_ADDRESS           0x44
#define CMD_SET_RAM_Y_ADDRESS           0x45
#define CMD_SET_RAM_X_COUNTER           0x4E
#define CMD_SET_RAM_Y_COUNTER           0x4F
#define CMD_BORDER_WAVEFORM_CTRL        0x3C
#define CMD_NOP                         0x7F

// =============================================================================
// Basic 5x7 Font (ASCII 32-127)
// =============================================================================
static const uint8_t font5x7[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // Space
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // !
    {0x00, 0x07, 0x00, 0x07, 0x00}, // "
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // #
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // $
    {0x23, 0x13, 0x08, 0x64, 0x62}, // %
    {0x36, 0x49, 0x55, 0x22, 0x50}, // &
    {0x00, 0x05, 0x03, 0x00, 0x00}, // '
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // (
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // )
    {0x08, 0x2A, 0x1C, 0x2A, 0x08}, // *
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // +
    {0x00, 0x50, 0x30, 0x00, 0x00}, // ,
    {0x08, 0x08, 0x08, 0x08, 0x08}, // -
    {0x00, 0x60, 0x60, 0x00, 0x00}, // .
    {0x20, 0x10, 0x08, 0x04, 0x02}, // /
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 9
    {0x00, 0x36, 0x36, 0x00, 0x00}, // :
    {0x00, 0x56, 0x36, 0x00, 0x00}, // ;
    {0x00, 0x08, 0x14, 0x22, 0x41}, // <
    {0x14, 0x14, 0x14, 0x14, 0x14}, // =
    {0x41, 0x22, 0x14, 0x08, 0x00}, // >
    {0x02, 0x01, 0x51, 0x09, 0x06}, // ?
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // @
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // A
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // B
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // C
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // D
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // E
    {0x7F, 0x09, 0x09, 0x01, 0x01}, // F
    {0x3E, 0x41, 0x41, 0x51, 0x32}, // G
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // H
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // I
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // J
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // K
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // L
    {0x7F, 0x02, 0x04, 0x02, 0x7F}, // M
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // N
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // O
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // P
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // Q
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // R
    {0x46, 0x49, 0x49, 0x49, 0x31}, // S
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // T
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // U
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // V
    {0x7F, 0x20, 0x18, 0x20, 0x7F}, // W
    {0x63, 0x14, 0x08, 0x14, 0x63}, // X
    {0x03, 0x04, 0x78, 0x04, 0x03}, // Y
    {0x61, 0x51, 0x49, 0x45, 0x43}, // Z
    {0x00, 0x00, 0x7F, 0x41, 0x41}, // [
    {0x02, 0x04, 0x08, 0x10, 0x20}, // backslash
    {0x41, 0x41, 0x7F, 0x00, 0x00}, // ]
    {0x04, 0x02, 0x01, 0x02, 0x04}, // ^
    {0x40, 0x40, 0x40, 0x40, 0x40}, // _
    {0x00, 0x01, 0x02, 0x04, 0x00}, // `
    {0x20, 0x54, 0x54, 0x54, 0x78}, // a
    {0x7F, 0x48, 0x44, 0x44, 0x38}, // b
    {0x38, 0x44, 0x44, 0x44, 0x20}, // c
    {0x38, 0x44, 0x44, 0x48, 0x7F}, // d
    {0x38, 0x54, 0x54, 0x54, 0x18}, // e
    {0x08, 0x7E, 0x09, 0x01, 0x02}, // f
    {0x08, 0x14, 0x54, 0x54, 0x3C}, // g
    {0x7F, 0x08, 0x04, 0x04, 0x78}, // h
    {0x00, 0x44, 0x7D, 0x40, 0x00}, // i
    {0x20, 0x40, 0x44, 0x3D, 0x00}, // j
    {0x00, 0x7F, 0x10, 0x28, 0x44}, // k
    {0x00, 0x41, 0x7F, 0x40, 0x00}, // l
    {0x7C, 0x04, 0x18, 0x04, 0x78}, // m
    {0x7C, 0x08, 0x04, 0x04, 0x78}, // n
    {0x38, 0x44, 0x44, 0x44, 0x38}, // o
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // p
    {0x08, 0x14, 0x14, 0x18, 0x7C}, // q
    {0x7C, 0x08, 0x04, 0x04, 0x08}, // r
    {0x48, 0x54, 0x54, 0x54, 0x20}, // s
    {0x04, 0x3F, 0x44, 0x40, 0x20}, // t
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // u
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, // v
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, // w
    {0x44, 0x28, 0x10, 0x28, 0x44}, // x
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, // y
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // z
    {0x00, 0x08, 0x36, 0x41, 0x00}, // {
    {0x00, 0x00, 0x7F, 0x00, 0x00}, // |
    {0x00, 0x41, 0x36, 0x08, 0x00}, // }
    {0x08, 0x08, 0x2A, 0x1C, 0x08}, // ~
    {0x08, 0x1C, 0x2A, 0x08, 0x08}, // DEL (arrow)
};

// Note: Icons removed - not currently used (YAGNI)

// =============================================================================
// Private Functions
// =============================================================================

static void epaper_gpio_init(const epaper_config_t *config)
{
    gpio_config_t io_conf = {};
    
    // Output pins: CS, DC, RST
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << config->cs_pin) | 
                           (1ULL << config->dc_pin) | 
                           (1ULL << config->rst_pin);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
    
    // Input pin: BUSY
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << config->busy_pin);
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io_conf);
    
    // Set initial states
    gpio_set_level(config->cs_pin, 1);
    gpio_set_level(config->dc_pin, 0);
    gpio_set_level(config->rst_pin, 1);
}

static void epaper_spi_send(epaper_handle_t *handle, const uint8_t *data, size_t len)
{
    if (len == 0) return;
    
    spi_transaction_t t = {};
    t.length = len * 8;
    t.tx_buffer = data;
    
    gpio_set_level(handle->config.cs_pin, 0);
    spi_device_polling_transmit(handle->spi, &t);
    gpio_set_level(handle->config.cs_pin, 1);
}

static void epaper_send_command(epaper_handle_t *handle, uint8_t cmd)
{
    gpio_set_level(handle->config.dc_pin, 0); // Command mode
    epaper_spi_send(handle, &cmd, 1);
}

static void epaper_send_data(epaper_handle_t *handle, uint8_t data)
{
    gpio_set_level(handle->config.dc_pin, 1); // Data mode
    epaper_spi_send(handle, &data, 1);
}

static void epaper_send_data_buffer(epaper_handle_t *handle, const uint8_t *data, size_t len)
{
    gpio_set_level(handle->config.dc_pin, 1); // Data mode
    epaper_spi_send(handle, data, len);
}

static void epaper_wait_busy(epaper_handle_t *handle)
{
    ESP_LOGD(TAG, "Waiting for display...");
    int timeout = 3000; // 3 second timeout
    while (gpio_get_level(handle->config.busy_pin) == 1 && timeout > 0) {
        vTaskDelay(pdMS_TO_TICKS(10));
        timeout -= 10;
    }
    if (timeout <= 0) {
        ESP_LOGW(TAG, "Display busy timeout");
    }
}

static void epaper_reset(epaper_handle_t *handle)
{
    gpio_set_level(handle->config.rst_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(handle->config.rst_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(handle->config.rst_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
    epaper_wait_busy(handle);
}

static void epaper_set_window(epaper_handle_t *handle, uint16_t x_start, uint16_t y_start, 
                              uint16_t x_end, uint16_t y_end)
{
    epaper_send_command(handle, CMD_SET_RAM_X_ADDRESS);
    epaper_send_data(handle, (x_start >> 3) & 0xFF);
    epaper_send_data(handle, (x_end >> 3) & 0xFF);
    
    epaper_send_command(handle, CMD_SET_RAM_Y_ADDRESS);
    epaper_send_data(handle, y_start & 0xFF);
    epaper_send_data(handle, (y_start >> 8) & 0xFF);
    epaper_send_data(handle, y_end & 0xFF);
    epaper_send_data(handle, (y_end >> 8) & 0xFF);
}

static void epaper_set_cursor(epaper_handle_t *handle, uint16_t x, uint16_t y)
{
    epaper_send_command(handle, CMD_SET_RAM_X_COUNTER);
    epaper_send_data(handle, (x >> 3) & 0xFF);
    
    epaper_send_command(handle, CMD_SET_RAM_Y_COUNTER);
    epaper_send_data(handle, y & 0xFF);
    epaper_send_data(handle, (y >> 8) & 0xFF);
}

static void epaper_turn_on_display(epaper_handle_t *handle)
{
    epaper_send_command(handle, CMD_DISPLAY_UPDATE_CTRL_2);
    epaper_send_data(handle, 0xF7);
    epaper_send_command(handle, CMD_MASTER_ACTIVATION);
    epaper_wait_busy(handle);
}

// =============================================================================
// Public Functions
// =============================================================================

void epaper_get_default_config(epaper_config_t *config)
{
    config->mosi_pin = (gpio_num_t)CONFIG_EPAPER_SPI_MOSI_GPIO;
    config->clk_pin = (gpio_num_t)CONFIG_EPAPER_SPI_CLK_GPIO;
    config->cs_pin = (gpio_num_t)CONFIG_EPAPER_CS_GPIO;
    config->dc_pin = (gpio_num_t)CONFIG_EPAPER_DC_GPIO;
    config->rst_pin = (gpio_num_t)CONFIG_EPAPER_RST_GPIO;
    config->busy_pin = (gpio_num_t)CONFIG_EPAPER_BUSY_GPIO;
    config->spi_host = SPI2_HOST;
}

esp_err_t epaper_init(epaper_handle_t *handle, const epaper_config_t *config)
{
    if (!handle || !config) {
        return ESP_ERR_INVALID_ARG;
    }
    
    memset(handle, 0, sizeof(epaper_handle_t));
    memcpy(&handle->config, config, sizeof(epaper_config_t));
    
    // Allocate frame buffer
    handle->frame_buffer = (uint8_t *)heap_caps_calloc(1, EPAPER_BUFFER_SIZE, MALLOC_CAP_DMA);
    if (!handle->frame_buffer) {
        ESP_LOGE(TAG, "Failed to allocate frame buffer");
        return ESP_ERR_NO_MEM;
    }
    
    // Initialize frame buffer to white (all 1s)
    memset(handle->frame_buffer, 0xFF, EPAPER_BUFFER_SIZE);
    
    // Initialize GPIO
    epaper_gpio_init(config);
    
    // Initialize SPI
    spi_bus_config_t buscfg = {};
    buscfg.mosi_io_num = config->mosi_pin;
    buscfg.miso_io_num = -1;
    buscfg.sclk_io_num = config->clk_pin;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = EPAPER_BUFFER_SIZE + 8;
    
    esp_err_t ret = spi_bus_initialize(config->spi_host, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
        free(handle->frame_buffer);
        return ret;
    }
    
    spi_device_interface_config_t devcfg = {};
    devcfg.clock_speed_hz = 4 * 1000 * 1000; // 4 MHz
    devcfg.mode = 0;
    devcfg.spics_io_num = -1; // We control CS manually
    devcfg.queue_size = 1;
    
    ret = spi_bus_add_device(config->spi_host, &devcfg, &handle->spi);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI device add failed: %s", esp_err_to_name(ret));
        spi_bus_free(config->spi_host);
        free(handle->frame_buffer);
        return ret;
    }
    
    // Hardware reset
    epaper_reset(handle);
    
    // Send initialization sequence for SSD1680
    epaper_send_command(handle, CMD_SW_RESET);
    epaper_wait_busy(handle);
    
    // Driver output control
    epaper_send_command(handle, CMD_DRIVER_OUTPUT_CONTROL);
    epaper_send_data(handle, (EPAPER_HEIGHT - 1) & 0xFF);
    epaper_send_data(handle, ((EPAPER_HEIGHT - 1) >> 8) & 0xFF);
    epaper_send_data(handle, 0x00);
    
    // Data entry mode
    epaper_send_command(handle, CMD_DATA_ENTRY_MODE);
    epaper_send_data(handle, 0x03); // Y increment, X increment
    
    // Set window
    epaper_set_window(handle, 0, 0, EPAPER_WIDTH - 1, EPAPER_HEIGHT - 1);
    
    // Border waveform
    epaper_send_command(handle, CMD_BORDER_WAVEFORM_CTRL);
    epaper_send_data(handle, 0x05);
    
    // Temperature sensor selection: internal
    epaper_send_command(handle, CMD_TEMPERATURE_SENSOR_CTRL);
    epaper_send_data(handle, 0x80);
    
    // Set cursor
    epaper_set_cursor(handle, 0, 0);
    epaper_wait_busy(handle);
    
    handle->initialized = true;
    ESP_LOGI(TAG, "E-Paper display initialized (%dx%d)", EPAPER_WIDTH, EPAPER_HEIGHT);
    
    return ESP_OK;
}

esp_err_t epaper_deinit(epaper_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    epaper_sleep(handle);
    
    spi_bus_remove_device(handle->spi);
    spi_bus_free(handle->config.spi_host);
    
    if (handle->frame_buffer) {
        free(handle->frame_buffer);
        handle->frame_buffer = NULL;
    }
    
    handle->initialized = false;
    return ESP_OK;
}

esp_err_t epaper_clear(epaper_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    epaper_set_window(handle, 0, 0, EPAPER_WIDTH - 1, EPAPER_HEIGHT - 1);
    epaper_set_cursor(handle, 0, 0);
    
    epaper_send_command(handle, CMD_WRITE_RAM_BW);
    for (int i = 0; i < EPAPER_BUFFER_SIZE; i++) {
        epaper_send_data(handle, 0xFF);
    }
    
    epaper_turn_on_display(handle);
    memset(handle->frame_buffer, 0xFF, EPAPER_BUFFER_SIZE);
    
    return ESP_OK;
}

void epaper_clear_buffer(epaper_handle_t *handle)
{
    if (handle && handle->frame_buffer) {
        memset(handle->frame_buffer, 0xFF, EPAPER_BUFFER_SIZE);
    }
}

esp_err_t epaper_update(epaper_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    epaper_set_window(handle, 0, 0, EPAPER_WIDTH - 1, EPAPER_HEIGHT - 1);
    epaper_set_cursor(handle, 0, 0);
    
    epaper_send_command(handle, CMD_WRITE_RAM_BW);
    epaper_send_data_buffer(handle, handle->frame_buffer, EPAPER_BUFFER_SIZE);
    
    epaper_turn_on_display(handle);
    
    return ESP_OK;
}

esp_err_t epaper_sleep(epaper_handle_t *handle)
{
    if (!handle || !handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    epaper_send_command(handle, CMD_DEEP_SLEEP_MODE);
    epaper_send_data(handle, 0x01);
    vTaskDelay(pdMS_TO_TICKS(100));
    
    ESP_LOGI(TAG, "Display entered deep sleep");
    return ESP_OK;
}

esp_err_t epaper_wake(epaper_handle_t *handle)
{
    if (!handle) {
        return ESP_ERR_INVALID_STATE;
    }
    
    epaper_reset(handle);
    epaper_wait_busy(handle);
    
    ESP_LOGI(TAG, "Display woke from sleep");
    return ESP_OK;
}

void epaper_draw_pixel(epaper_handle_t *handle, uint16_t x, uint16_t y, uint8_t color)
{
    if (!handle || !handle->frame_buffer) return;
    if (x >= EPAPER_WIDTH || y >= EPAPER_HEIGHT) return;
    
    uint32_t addr = (x / 8) + (y * (EPAPER_WIDTH / 8));
    uint8_t bit = 7 - (x % 8);
    
    if (color) {
        handle->frame_buffer[addr] |= (1 << bit);  // White
    } else {
        handle->frame_buffer[addr] &= ~(1 << bit); // Black
    }
}

void epaper_draw_char(epaper_handle_t *handle, uint16_t x, uint16_t y, char ch, uint8_t size)
{
    if (!handle) return;
    
    uint8_t idx = (uint8_t)ch;
    if (idx < 32 || idx > 127) idx = 32; // Default to space
    idx -= 32;
    
    for (int i = 0; i < 5; i++) {
        uint8_t line = font5x7[idx][i];
        for (int j = 0; j < 7; j++) {
            if (line & (1 << j)) {
                if (size == 1) {
                    epaper_draw_pixel(handle, x + i, y + j, 0); // Black
                } else {
                    for (int dx = 0; dx < size; dx++) {
                        for (int dy = 0; dy < size; dy++) {
                            epaper_draw_pixel(handle, x + i * size + dx, y + j * size + dy, 0);
                        }
                    }
                }
            }
        }
    }
}

void epaper_draw_string(epaper_handle_t *handle, uint16_t x, uint16_t y, const char *str, uint8_t size)
{
    if (!handle || !str) return;
    
    uint16_t cursor_x = x;
    while (*str) {
        if (*str == '\n') {
            cursor_x = x;
            y += 8 * size;
        } else {
            epaper_draw_char(handle, cursor_x, y, *str, size);
            cursor_x += 6 * size;
        }
        str++;
    }
}

void epaper_draw_hline(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t length, uint8_t color)
{
    for (uint16_t i = 0; i < length; i++) {
        epaper_draw_pixel(handle, x + i, y, color);
    }
}

void epaper_draw_rect(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t color)
{
    for (uint16_t i = 0; i < w; i++) {
        epaper_draw_pixel(handle, x + i, y, color);
        epaper_draw_pixel(handle, x + i, y + h - 1, color);
    }
    for (uint16_t i = 0; i < h; i++) {
        epaper_draw_pixel(handle, x, y + i, color);
        epaper_draw_pixel(handle, x + w - 1, y + i, color);
    }
}

void epaper_fill_rect(epaper_handle_t *handle, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t color)
{
    for (uint16_t j = 0; j < h; j++) {
        for (uint16_t i = 0; i < w; i++) {
            epaper_draw_pixel(handle, x + i, y + j, color);
        }
    }
}

static const char* get_aq_string(uint8_t aq)
{
    static const char* const aq_strings[] = {
        "Unknown", "Good", "Fair", "Moderate", "Poor", "V.Poor"
    };
    return (aq <= 5) ? aq_strings[aq] : "Extreme";
}

esp_err_t epaper_display_sensor_data(epaper_handle_t *handle, const epaper_sensor_data_t *data)
{
    if (!handle || !handle->initialized || !data) {
        return ESP_ERR_INVALID_ARG;
    }
    
    epaper_clear_buffer(handle);
    char buf[32];
    
    // Title
    epaper_draw_string(handle, 2, 2, "Air Quality Monitor", 1);
    epaper_draw_hline(handle, 0, 12, EPAPER_WIDTH, 0);
    
    // Status bar
    if (data->matter_connected) {
        epaper_draw_string(handle, 2, 16, "[Matter OK]", 1);
    } else {
        epaper_draw_string(handle, 2, 16, "[Pairing...]", 1);
    }
    
    if (data->wifi_ssid) {
        snprintf(buf, sizeof(buf), "WiFi: %.8s", data->wifi_ssid);
        epaper_draw_string(handle, 70, 16, buf, 1);
    }
    
    epaper_draw_hline(handle, 0, 26, EPAPER_WIDTH, 0);
    
    uint16_t y_pos = 32;
    
    // Temperature
    if (data->has_temp) {
        snprintf(buf, sizeof(buf), "Temp: %.1f C", data->temperature);
        epaper_draw_string(handle, 4, y_pos, buf, 2);
        y_pos += 20;
    }
    
    // Humidity
    if (data->has_hum) {
        snprintf(buf, sizeof(buf), "Humid: %.1f %%", data->humidity);
        epaper_draw_string(handle, 4, y_pos, buf, 2);
        y_pos += 20;
    }
    
    // Pressure
    if (data->has_press) {
        snprintf(buf, sizeof(buf), "Press: %.0f hPa", data->pressure);
        epaper_draw_string(handle, 4, y_pos, buf, 2);
        y_pos += 20;
    }
    
    // Air Quality
    if (data->has_aq) {
        epaper_draw_hline(handle, 0, y_pos, EPAPER_WIDTH, 0);
        y_pos += 4;
        
        snprintf(buf, sizeof(buf), "AQ: %s", get_aq_string(data->air_quality));
        epaper_draw_string(handle, 4, y_pos, buf, 2);
        y_pos += 18;
        
        snprintf(buf, sizeof(buf), "VOC: %ld", (long)data->voc_index);
        epaper_draw_string(handle, 4, y_pos, buf, 1);
        y_pos += 12;
    }
    
    // Gas resistance (BME680)
    if (data->has_gas) {
        snprintf(buf, sizeof(buf), "Gas: %.1f kOhm", data->gas_resistance / 1000.0f);
        epaper_draw_string(handle, 4, y_pos, buf, 1);
    }
    
    return epaper_update(handle);
}

esp_err_t epaper_display_pairing_qr(epaper_handle_t *handle, const char *qr_data, const char *manual_code)
{
    if (!handle || !handle->initialized) {
        return ESP_ERR_INVALID_ARG;
    }
    
    epaper_clear_buffer(handle);
    
    // Title
    epaper_draw_string(handle, 2, 2, "Matter Pairing", 2);
    epaper_draw_hline(handle, 0, 22, EPAPER_WIDTH, 0);
    
    // Instructions
    epaper_draw_string(handle, 2, 28, "Scan with Apple Home", 1);
    epaper_draw_string(handle, 2, 38, "or Google Home app", 1);
    
    epaper_draw_hline(handle, 0, 50, EPAPER_WIDTH, 0);
    
    // QR Placeholder (real QR would need qrcode library)
    epaper_draw_rect(handle, 30, 55, 60, 60, 0);
    epaper_draw_string(handle, 45, 80, "QR", 2);
    
    // Manual code
    if (manual_code) {
        epaper_draw_string(handle, 2, 125, "Manual Code:", 1);
        epaper_draw_string(handle, 2, 138, manual_code, 2);
    }
    
    // QR payload info
    if (qr_data) {
        epaper_draw_string(handle, 2, 165, "Payload:", 1);
        // Truncate long payload
        char short_payload[24];
        snprintf(short_payload, sizeof(short_payload), "%.20s...", qr_data);
        epaper_draw_string(handle, 2, 175, short_payload, 1);
    }
    
    return epaper_update(handle);
}
