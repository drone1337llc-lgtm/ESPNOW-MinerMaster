#ifdef SD_DEBUG_ENABLED
#ifndef SD_LOGGER_H
#define SD_LOGGER_H

#include <SD.h>
#include <SPI.h>
#include "boards.h"

// ============================================================================
// SD LOGGER CONFIGURATION - Default values if not defined in config.h
// ============================================================================
#ifndef SD_LOG_FILE
#define SD_LOG_FILE "/mining_log.txt"
#endif

#ifndef SD_MAX_LOG_SIZE
#define SD_MAX_LOG_SIZE 1048576 // 1MB
#endif

#ifndef SD_LOG_FLUSH_LINES
#define SD_LOG_FLUSH_LINES 10
#endif

// ============================================================================
// SD LOGGER CLASS
// ============================================================================
class SD_Logger
{
public:
    SD_Logger();

    bool begin(uint8_t cs = SD_CS_PIN);
    void log(const char *format, ...);
    void logln(const String &message);
    void flush();
    void close();

    // File Operations
    bool fileExists(const char *path);
    uint32_t getFileSize(const char *path);
    void rotateLog();

    // Stats
    uint32_t getLogLines() { return _logLines; }
    uint32_t getLogBytes() { return _logBytes; }

private:
    File _logFile;
    uint32_t _logLines;
    uint32_t _logBytes;
    bool _initialized;

    void checkRotation();
};

extern SD_Logger SDLog;

#endif
#endif