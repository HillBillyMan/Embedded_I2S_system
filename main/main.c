/*
 * ESP-IDF I2S Microphone to Amplifier Passthrough
 *
 * Reads sound from an I2S microphone (e.g., INMP441) on I2S_NUM_0
 * and sends it directly to an I2S amplifier (e.g., MAX98357A) on I2S_NUM_1.
 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "esp_check.h" // For error checking

// --- MODIFIED ---
// RX (Microphone) Port and Pins
#define I2S_RX_PORT         I2S_NUM_0
#define I2S_RX_WS_PIN       7
#define I2S_RX_SD_PIN       5  // Data IN
#define I2S_RX_SCK_PIN      6

// +++ NEW +++
// TX (Amplifier) Port and Pins
// (Update these to your board's connections)
#define I2S_TX_PORT         I2S_NUM_1
#define I2S_TX_WS_PIN       10 // Also called LRC
#define I2S_TX_SD_PIN       12 // Data OUT
#define I2S_TX_SCK_PIN      11 // Also called BCLK

// I2S Configuration (Must be the same for RX and TX)
#define I2S_SAMPLE_RATE     16000
#define I2S_SAMPLE_BITS     I2S_BITS_PER_SAMPLE_16BIT
#define I2S_CHANNEL_FORMAT  I2S_CHANNEL_FMT_ONLY_LEFT // Using mono

// I2S DMA Buffer
#define I2S_DMA_BUF_LEN     64
#define I2S_DMA_BUF_COUNT   8

// Buffer for I2S data
#define I2S_READ_SAMPLES    64
int16_t sBuffer[I2S_READ_SAMPLES];

static const char *TAG2 = "I2S_PASSTHROUGH";

// --- MODIFIED ---
/**
 * @brief Install I2S RX (Microphone) driver
 */
void i2s_rx_install() {
    const i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX), // RX Master
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_SAMPLE_BITS,
        .channel_format = I2S_CHANNEL_FORMAT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = 0,
        .dma_buf_count = I2S_DMA_BUF_COUNT,
        .dma_buf_len = I2S_DMA_BUF_LEN,
        .use_apll = false
    };

    esp_err_t err = i2s_driver_install(I2S_RX_PORT, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG2, "Failed to install I2S RX driver: %d", err);
        while (true);
    }
    ESP_LOGI(TAG2, "I2S RX driver installed.");
}

// --- MODIFIED ---
/**
 * @brief Set I2S RX (Microphone) pin configuration
 */
void i2s_rx_setpin() {
    const i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_RX_SCK_PIN,
        .ws_io_num = I2S_RX_WS_PIN,
        .data_out_num = I2S_PIN_NO_CHANGE, // Not used
        .data_in_num = I2S_RX_SD_PIN      // Data IN
    };

    esp_err_t err = i2s_set_pin(I2S_RX_PORT, &pin_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG2, "Failed to set I2S RX pins: %d", err);
        while (true);
    }
    ESP_LOGI(TAG2, "I2S RX pins set.");
}


// +++ NEW +++
/**
 * @brief Install I2S TX (Amplifier) driver
 */
void i2s_tx_install() {
    const i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX), // TX Master
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_SAMPLE_BITS,
        .channel_format = I2S_CHANNEL_FORMAT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = 0,
        .dma_buf_count = I2S_DMA_BUF_COUNT,
        .dma_buf_len = I2S_DMA_BUF_LEN,
        .use_apll = false
    };

    esp_err_t err = i2s_driver_install(I2S_TX_PORT, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG2, "Failed to install I2S TX driver: %d", err);
        while (true);
    }
    ESP_LOGI(TAG2, "I2S TX driver installed.");
}

// +++ NEW +++
/**
 * @brief Set I2S TX (Amplifier) pin configuration
 */
void i2s_tx_setpin() {
    const i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_TX_SCK_PIN,
        .ws_io_num = I2S_TX_WS_PIN,
        .data_out_num = I2S_TX_SD_PIN,     // Data OUT
        .data_in_num = I2S_PIN_NO_CHANGE // Not used
    };

    esp_err_t err = i2s_set_pin(I2S_TX_PORT, &pin_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG2, "Failed to set I2S TX pins: %d", err);
        while (true);
    }
    ESP_LOGI(TAG2, "I2S TX pins set.");
}


/**
 * @brief Main application entry point
 */
void app_main(void)
{
    // Print a startup message
    printf("\nESP-IDF I2S Mic to Amp Passthrough\n");

    // Delay for 1 second
    vTaskDelay(pdMS_TO_TICKS(1000));

    // --- MODIFIED ---
    // Set up I2S RX (Microphone)
    i2s_rx_install();
    i2s_rx_setpin();
    i2s_start(I2S_RX_PORT);

    // +++ NEW +++
    // Set up I2S TX (Amplifier)
    i2s_tx_install();
    i2s_tx_setpin();
    i2s_start(I2S_TX_PORT);

    // Delay for 500ms
    vTaskDelay(pdMS_TO_TICKS(500));

    // --- MODIFIED ---
    // Main loop: Read from MIC and write to AMP
    while (1) {
        
        // --- MODIFIED for plotting a single sample ---
        // False print statements to "lock range" on serial plotter display
        int rangelimit = 30000; // 16-bit range is ~-32k to +32k
        printf("%d ", (rangelimit * -1));
        printf("%d ", rangelimit);

        // Get I2S data from microphone
        size_t bytes_read = 0;
        size_t bytes_to_read = I2S_READ_SAMPLES * sizeof(int16_t);
        esp_err_t result = i2s_read(I2S_RX_PORT, &sBuffer, bytes_to_read, &bytes_read, portMAX_DELAY);

        if (result == ESP_OK && bytes_read > 0)
        {
            // +++ THIS IS THE NEW FUNCTION +++
            // Write the exact same data to the amplifier
            size_t bytes_written = 0;
            esp_err_t tx_result = i2s_write(I2S_TX_PORT, &sBuffer, bytes_read, &bytes_written, portMAX_DELAY);

            if (tx_result != ESP_OK) {
                ESP_LOGE(TAG2, "I2S Write Error: %d", tx_result);
            }
            if (bytes_written != bytes_read) {
                ESP_LOGW(TAG2, "I2S Write underrun (read %d, wrote %d)", bytes_read, bytes_written);
            }

            // Print the first sample to the serial plotter
            printf("%d\n", sBuffer[0]);

        } else {
            ESP_LOGE(TAG2, "I2S Read Error: %d", result);
            // Print 0 on error
            printf("0\n");
        }
    }
}