#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================================
// ⚙️ USER CONFIGURATION
// ============================================================================

// --- Network ---

//#define WIFI_CHANNEL 6 // Master 2
#define ESP_NOW_PMK "01234567890123456789012345678901"
#define MAX_WORKERS 4

// --- Master ESP-NOW MAC (from Master Serial Output) ---
#define WIFI_CHANNEL 1 // Master 1
//#define MASTER_ESPNOW_MAC {0xE0, 0x72, 0xA1, 0xE8, 0x0C, 0x48} // Master 1
//#define WIFI_CHANNEL 6  // Master 2 
//#define MASTER_ESPNOW_MAC {0xE0, 0x72, 0xA1, 0xE9, 0x30, 0x0C} // Master 2

// --- AP Mode Settings (Master) ---
#define AP_SSID "ESP-Miner-Master"
#define AP_PASSWORD "" // ✅ EMPTY = OPEN NETWORK FOR TESTING

// --- STA Mode Settings (Master -> Router) ---
#define STA_SSID "Patricia27680"
#define STA_PASSWORD "FluffyBentley"

// --- Mining ---
#define POLL_INTERVAL_MS 200
#define DIFFICULTY_ADJUST_MS 60000
#define TARGET_SUCCESS_RATE 0.90f
#define MIN_DIFFICULTY 0.001f
#define MAX_DIFFICULTY 0.1f
#define DIFFICULTY_STEP 0.5f
#define SHARE_SUBMIT_TIMEOUT_MS 5000
#ifndef HASH_BATCH_SIZE
#define HASH_BATCH_SIZE 64
#endif

#ifndef MINING_STACK_SIZE
#define MINING_STACK_SIZE 12000
#endif
#define HEARTBEAT_TIMEOUT_MS 15000

// --- SD Card Debug Logging ---
#define SD_DEBUG_ENABLED 1
#define SD_LOG_FILE "/mining_log.txt"
#define SD_MAX_LOG_SIZE 1048576
#define SD_LOG_FLUSH_LINES 10

// --- RTC ---
#define RTC_SYNC_ENABLED 1
#define RTC_BACKUP_ENABLED 1

// --- Debug ---
#define DEBUG_ENABLED 1
#define DEBUG_PRINTF(...) \
    if (DEBUG_ENABLED)    \
    Serial.printf(__VA_ARGS__)

// --- Protocol Commands ---
#define CMD_HELLO 0x01
#define CMD_ASSIGN_ID 0x02
#define CMD_JOB 0x03
#define CMD_RESULT 0x04
#define CMD_HEARTBEAT 0x05
#define CMD_PING 0x06

// ============================================================================
// MASTER SPECIFIC
// ============================================================================
#ifdef MASTER_DEVICE
#include "boards.h"

#define LED_PIN 48 
#define LED_CHANNEL 0
#define LED_FREQ 5000
#define LED_RESOLUTION 8
#define FADE_SPEED_MS 15
#define FAST_BLINK_MS 100
#define SERIAL_OUTPUT_INTERVAL_MS 1000
#define LED_UPDATE_INTERVAL_MS 10
#define I2C_SDA_PIN 8
#define I2C_SCL_PIN 9
#endif

// ============================================================================
// WORKER SPECIFIC
// ============================================================================
#ifdef WORKER_DEVICE

#ifdef BOARD_ESP32DEV
#define LED_PIN 2
#elif defined(BOARD_ESP32S3)
#define LED_PIN 48
#elif defined(BOARD_ESP32C3)
#define LED_PIN 8
#else
#define LED_PIN 48
#endif

#define LED_UPDATE_INTERVAL_MS 10
#define SERIAL_OUTPUT_INTERVAL_MS 1000

#ifndef I2C_SDA_PIN
#define I2C_SDA_PIN 21
#endif
#ifndef I2C_SCL_PIN
#define I2C_SCL_PIN 22
#endif
#endif

#endif
