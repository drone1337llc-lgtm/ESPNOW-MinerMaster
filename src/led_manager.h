#ifndef LED_MANAGER_H
#define LED_MANAGER_H

#include <Arduino.h>
#include <atomic>
#include <Adafruit_NeoPixel.h>
#include "config.h"

// NeoPixel Configuration
#define RGB_PIN 48
#define NUMPIXELS 1
#define NEOPIXEL_TYPE (NEO_GRB + NEO_KHZ800)

// LED Status Patterns
enum LedPattern
{
    LED_OFF = 0,
    LED_STARTUP,        // Rainbow boot sequence
    LED_CONNECTING,     // Cyan breathing
    LED_POOL_CONNECTED, // Solid cyan
    LED_MINING_IDLE,    // Slow breathing blue
    LED_MINING_ACTIVE,  // Solid green
    LED_SHARE_FOUND,    // Quick flash yellow
    LED_SHARE_ACCEPTED, // Green pulse
    LED_SHARE_REJECTED, // Red flash
    LED_ERROR,          // Fast red blink
    LED_NO_JOB,         // Orange slow blink
    LED_NO_HEARTBEAT    // Purple fast blink
};

class LedManager
{
public:
    static LedManager &getInstance();

    void begin();
    void setPattern(LedPattern pattern);
    LedPattern getPattern() const { return m_current_pattern.load(std::memory_order_acquire); }
    void update();
    void setColor(uint8_t r, uint8_t g, uint8_t b);
    void setBrightness(uint8_t brightness);

private:
    LedManager();
    LedManager(const LedManager &) = delete;
    LedManager &operator=(const LedManager &) = delete;

    Adafruit_NeoPixel *m_pixels;
    std::atomic<LedPattern> m_current_pattern{LED_OFF};
    uint32_t m_last_update = 0;
    uint32_t m_pattern_timer = 0;
    uint8_t m_brightness = 50;

    // Current RGB values
    uint8_t m_current_r = 0;
    uint8_t m_current_g = 0;
    uint8_t m_current_b = 0;

    void setLedRGB(uint8_t r, uint8_t g, uint8_t b);
    void updatePattern(LedPattern pattern, uint32_t now);
    void breatheEffect(uint8_t baseR, uint8_t baseG, uint8_t baseB, uint32_t now);
    void blinkEffect(uint8_t onR, uint8_t onG, uint8_t onB,
                     uint8_t offR, uint8_t offG, uint8_t offB,
                     uint32_t interval, uint32_t now);
    void flashEffect(uint8_t flashR, uint8_t flashG, uint8_t flashB,
                     uint8_t baseR, uint8_t baseG, uint8_t baseB, uint32_t now);
    void rainbowEffect(uint32_t now);
};

#define LED LedManager::getInstance()

#endif
