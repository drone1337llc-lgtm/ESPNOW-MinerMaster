#ifdef SD_DEBUG_ENABLED
#include "sd_logger.h"
#include "rtc_driver.h"
#include <Arduino.h>
#include <stdarg.h>

// ============================================================================
// GLOBAL INSTANCE
// ============================================================================
SD_Logger SDLog;

// ============================================================================
// CONSTRUCTOR
// ============================================================================
SD_Logger::SD_Logger()
    : _logLines(0), _logBytes(0), _initialized(false)
{
}

// ============================================================================
// BEGIN - Initialize SD Card
// ============================================================================
bool SD_Logger::begin(uint8_t cs)
{
    Serial.println("[SD] Initializing SD card...");

    // SD.begin with correct signature for ESP32 Core 3.0+
    if (!SD.begin(cs, SPI, 4000000))
    {
        Serial.println("[SD] Mount failed!");
        return false;
    }

    uint8_t cardType = SD.cardType();
    if (cardType == CARD_NONE)
    {
        Serial.println("[SD] No card attached");
        return false;
    }

    Serial.printf("[SD] Card Type: %s, Size: %lluMB\n",
                  cardType == CARD_SDHC ? "SDHC" : "SD",
                  SD.cardSize() / (1024 * 1024));

    // Open log file for append
    _logFile = SD.open(SD_LOG_FILE, FILE_APPEND);
    if (!_logFile)
    {
        // Try create new file
        _logFile = SD.open(SD_LOG_FILE, FILE_WRITE);
    }

    if (!_logFile)
    {
        Serial.println("[SD] Failed to open log file");
        return false;
    }

    _initialized = true;
    logln("=== Mining Session Started ===");
    Serial.println("[SD] SD Logger initialized");

    return true;
}

// ============================================================================
// LOG - Write formatted message
// ============================================================================
void SD_Logger::log(const char *format, ...)
{
    if (!_initialized || !_logFile)
        return;

    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    _logFile.print(buffer);
    _logBytes += strlen(buffer);

    checkRotation();
}

// ============================================================================
// LOGLN - Write message with timestamp
// ============================================================================
void SD_Logger::logln(const String &message)
{
    if (!_initialized || !_logFile)
        return;

    DateTime dt = RTC.getDateTime();
    _logFile.printf("[%s] %s\n", dt.toString().c_str(), message.c_str());
    _logLines++;
    _logBytes += message.length() + 20;

    if (_logLines % SD_LOG_FLUSH_LINES == 0)
    {
        flush();
    }

    checkRotation();
}

// ============================================================================
// FLUSH - Write buffered data to file
// ============================================================================
void SD_Logger::flush()
{
    if (_logFile)
        _logFile.flush();
}

// ============================================================================
// CLOSE - Close log file
// ============================================================================
void SD_Logger::close()
{
    if (_logFile)
    {
        logln("=== Mining Session Ended ===");
        _logFile.close();
    }
    _initialized = false;
}

// ============================================================================
// CHECK ROTATION - Check if log needs rotation
// ============================================================================
void SD_Logger::checkRotation()
{
    if (_logBytes >= SD_MAX_LOG_SIZE)
    {
        rotateLog();
    }
}

// ============================================================================
// ROTATE LOG - Archive old log and create new one
// ============================================================================
void SD_Logger::rotateLog()
{
    Serial.println("[SD] Rotating log file...");

    _logFile.close();

    // Remove old backup if exists
    if (SD.exists("/mining_log_old.txt"))
    {
        SD.remove("/mining_log_old.txt");
        Serial.println("[SD] Removed old backup");
    }

    // Rename current to backup
    SD.rename(SD_LOG_FILE, "/mining_log_old.txt");
    Serial.println("[SD] Archived current log");

    // Create new log file
    _logFile = SD.open(SD_LOG_FILE, FILE_WRITE);
    _logLines = 0;
    _logBytes = 0;

    logln("=== Log Rotated ===");
    Serial.println("[SD] Log rotation complete");
}

// ============================================================================
// FILE EXISTS - Check if file exists
// ============================================================================
bool SD_Logger::fileExists(const char *path)
{
    return SD.exists(path);
}

// ============================================================================
// GET FILE SIZE - Get size of file in bytes
// ============================================================================
uint32_t SD_Logger::getFileSize(const char *path)
{
    File f = SD.open(path, FILE_READ);
    if (!f)
        return 0;
    uint32_t size = f.size();
    f.close();
    return size;
}
#endif