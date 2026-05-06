#include "led_manager.h"
#include "config.h"

LedManager &LedManager::getInstance()
{
    static LedManager instance;
    return instance;
}

LedManager::LedManager()
    : m_pixels(nullptr), m_current_pattern(LED_OFF), m_last_update(0), m_pattern_timer(0), m_brightness(100), m_current_r(0), m_current_g(0), m_current_b(0)
{
}

void LedManager::begin()
{
    m_pixels = new Adafruit_NeoPixel(NUMPIXELS, RGB_PIN, NEOPIXEL_TYPE);
    m_pixels->begin();
    m_pixels->setBrightness(m_brightness);
    m_pixels->clear();
    m_pixels->show();
    Serial.println("[LED] NeoPixel initialized on GPIO 48");
}

void LedManager::setBrightness(uint8_t brightness)
{
    m_brightness = brightness;
    if (m_pixels)
    {
        m_pixels->setBrightness(m_brightness);
    }
}

void LedManager::setColor(uint8_t r, uint8_t g, uint8_t b)
{
    setLedRGB(r, g, b);
}

void LedManager::setLedRGB(uint8_t r, uint8_t g, uint8_t b)
{
    if (!m_pixels)
        return;

    // Apply brightness scaling
    uint8_t br = (r * m_brightness) / 255;
    uint8_t bg = (g * m_brightness) / 255;
    uint8_t bb = (b * m_brightness) / 255;

    m_current_r = br;
    m_current_g = bg;
    m_current_b = bb;

    m_pixels->setPixelColor(0, m_pixels->Color(br, bg, bb));
    m_pixels->show();
}

void LedManager::breatheEffect(uint8_t baseR, uint8_t baseG, uint8_t baseB, uint32_t now)
{
    // Breathing effect: 0-255-0 over ~2 seconds
    uint32_t breathPeriod = 2000;
    uint32_t breathPos = (now % breathPeriod) * 255 / breathPeriod;

    uint8_t breath_value;
    if (breathPos > 127)
    {
        breath_value = 255 - (breathPos - 128) * 2;
    }
    else
    {
        breath_value = breathPos * 2;
    }

    uint8_t r = (baseR * breath_value) / 255;
    uint8_t g = (baseG * breath_value) / 255;
    uint8_t b = (baseB * breath_value) / 255;

    setLedRGB(r, g, b);
}

void LedManager::blinkEffect(uint8_t onR, uint8_t onG, uint8_t onB,
                             uint8_t offR, uint8_t offG, uint8_t offB,
                             uint32_t interval, uint32_t now)
{
    if ((now / interval) % 2 == 0)
    {
        setLedRGB(onR, onG, onB);
    }
    else
    {
        setLedRGB(offR, offG, offB);
    }
}

void LedManager::flashEffect(uint8_t flashR, uint8_t flashG, uint8_t flashB,
                             uint8_t baseR, uint8_t baseG, uint8_t baseB, uint32_t now)
{
    // Quick flash pattern: 3 fast flashes then solid
    uint32_t flashInterval = 150;
    uint32_t flashCount = 6; // 3 on/off pairs
    uint32_t totalTime = flashInterval * flashCount;

    if (now % totalTime < flashInterval * 2)
    {
        // Flash on/off
        if ((now % (flashInterval * 2)) < flashInterval)
        {
            setLedRGB(flashR, flashG, flashB);
        }
        else
        {
            setLedRGB(0, 0, 0);
        }
    }
    else
    {
        // Solid base color
        setLedRGB(baseR, baseG, baseB);
    }
}

void LedManager::rainbowEffect(uint32_t now)
{
    // Rainbow boot sequence
    uint32_t bootTime = 3000;
    uint32_t elapsed = now % bootTime;
    uint8_t hue = (elapsed * 255) / bootTime;

    uint8_t r, g, b;
    // Simple rainbow approximation
    if (hue < 85)
    {
        r = 255 - hue * 3;
        g = hue * 3;
        b = 0;
    }
    else if (hue < 170)
    {
        hue -= 85;
        r = 0;
        g = 255 - hue * 3;
        b = hue * 3;
    }
    else
    {
        hue -= 170;
        r = hue * 3;
        g = 0;
        b = 255 - hue * 3;
    }

    setLedRGB(r, g, b);
}

void LedManager::setPattern(LedPattern pattern)
{
    m_current_pattern.store(pattern, std::memory_order_release);
    m_pattern_timer = millis();
    m_last_update = 0;
}

void LedManager::update()
{
    uint32_t now = millis();

    if (now - m_last_update < LED_UPDATE_INTERVAL_MS)
    {
        return;
    }

    m_last_update = now;
    updatePattern(m_current_pattern.load(std::memory_order_acquire), now);
}

void LedManager::updatePattern(LedPattern pattern, uint32_t now)
{
    switch (pattern)
    {
    case LED_OFF:
        setLedRGB(0, 0, 0);
        break;

    case LED_STARTUP:
        // Rainbow boot sequence
        rainbowEffect(now);
        if (now - m_pattern_timer > 3000)
        {
            setPattern(LED_CONNECTING);
        }
        break;

    case LED_CONNECTING:
        // Cyan breathing
        breatheEffect(0, 200, 200, now);
        break;

    case LED_POOL_CONNECTED:
        // Solid cyan
        setLedRGB(0, 150, 200);
        break;

    case LED_MINING_IDLE:
        // Slow breathing blue
        breatheEffect(0, 50, 150, now);
        break;

    case LED_MINING_ACTIVE:
        // Solid green
        setLedRGB(0, 200, 50);
        break;

    case LED_SHARE_FOUND:
        // Quick yellow flash (3 times) then back to active
        flashEffect(255, 255, 0, 0, 200, 50, now);
        // Auto-transition back to active after flashes
        if (now - m_pattern_timer > 1000)
        {
            setPattern(LED_MINING_ACTIVE);
        }
        break;

    case LED_SHARE_ACCEPTED:
        // Green pulse then solid
        breatheEffect(0, 255, 50, now);
        if (now - m_pattern_timer > 500)
        {
            setPattern(LED_MINING_ACTIVE);
        }
        break;

    case LED_SHARE_REJECTED:
        // Red flash then back to mining
        flashEffect(255, 50, 50, 0, 200, 50, now);
        if (now - m_pattern_timer > 1000)
        {
            setPattern(LED_MINING_ACTIVE);
        }
        break;

    case LED_ERROR:
        // Fast red blink
        blinkEffect(255, 0, 0, 0, 0, 0, 100, now);
        break;

    case LED_NO_JOB:
        // Orange slow blink
        blinkEffect(255, 100, 0, 50, 20, 0, 500, now);
        break;

    case LED_NO_HEARTBEAT:
        // Purple fast blink
        blinkEffect(150, 0, 150, 50, 0, 50, 250, now);
        break;

    default:
        setLedRGB(0, 0, 0);
        break;
    }
}
