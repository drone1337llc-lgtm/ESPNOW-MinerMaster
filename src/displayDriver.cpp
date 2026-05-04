#ifdef HAS_SCREEN
#include "displayDriver.h"
#include "boards.h"
#include "config.h"
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "tca9554_driver.h"

#define TFT_BL TFT_BL_PIN
#define TFT_DC LCD_DC_PIN
#define TFT_CS LCD_CS_PIN
#define TFT_MOSI LCD_MOSI_PIN
#define TFT_MISO LCD_MISO_PIN
#define TFT_SCLK LCD_SCK_PIN
#define TFT_RST_PIN LCD_RST_PIN

#define TFT_WIDTH 320
#define TFT_HEIGHT 480

#define BLACK 0x0000
#define WHITE 0xFFFF
#define GREY 0x7BEF
#define DARK_GREY 0x39E7
#define MINING_GREEN 0x07E0
#define ERROR_RED 0xF800
#define BLUE 0x001F
#define YELLOW 0xFFE0
#define CYAN 0x07FF

static SPISettings displaySPISettings(80000000, MSBFIRST, SPI_MODE0);

// Track last values for smart refresh
static int lastWorkers = -1;
static float lastHashrate = -1;
static String lastStatus = "";
static float lastDiff = -1;
static float lastAcc = -1;
static uint32_t lastUptimeMin = 0;
static uint8_t lastSecond = 255;
static uint8_t lastWorkerIds[10] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
static String lastTimeStr = "";
static uint32_t lastUptimeSec = 0;

static const uint8_t font[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00}, {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x14, 0x08, 0x3E, 0x08, 0x14}, {0x08, 0x08, 0x3E, 0x08, 0x08}, {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00}, {0x00, 0x56, 0x36, 0x00, 0x00}, {0x08, 0x14, 0x22, 0x41, 0x00}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x51, 0x09, 0x06}, {0x32, 0x49, 0x79, 0x41, 0x3E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7E, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7E, 0x41, 0x41, 0x21, 0x7E}, {0x7E, 0x49, 0x49, 0x49, 0x41}, {0x7E, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7E, 0x08, 0x08, 0x08, 0x7E}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7E, 0x02, 0x0C, 0x02, 0x7E}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7E, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7E, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x00}, {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x7F, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40}, {0x00, 0x01, 0x02, 0x04, 0x00}, {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x20}, {0x38, 0x44, 0x44, 0x48, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x02}, {0x0C, 0x52, 0x52, 0x52, 0x3E}, {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x44, 0x3D, 0x00}, {0x7F, 0x10, 0x28, 0x44, 0x00}, {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x18, 0x04, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38}, {0x7C, 0x14, 0x14, 0x14, 0x08}, {0x08, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x20}, {0x04, 0x3F, 0x44, 0x40, 0x20}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C}, {0x44, 0x28, 0x10, 0x28, 0x44}, {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00}};

bool isDST(int day, int month, int dow)
{
    if (month < 3 || month > 11)
        return false;
    if (month > 3 && month < 11)
        return true;
    int previousSunday = day - dow;
    if (month == 3)
        return previousSunday >= 8;
    return previousSunday <= 0;
}

void writeCommand(uint8_t cmd)
{
    digitalWrite(TFT_DC, LOW);
    digitalWrite(TFT_CS, LOW);
    SPI.transfer(cmd);
    digitalWrite(TFT_CS, HIGH);
}

void writeData(uint8_t data)
{
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_CS, LOW);
    SPI.transfer(data);
    digitalWrite(TFT_CS, HIGH);
}

void displayInit()
{
    writeCommand(0x01);
    delay(200);
    writeCommand(0x11);
    delay(200);
    writeCommand(0xC0);
    writeData(0x10);
    writeData(0x10);
    writeCommand(0xC1);
    writeData(0x41);
    writeCommand(0xC5);
    writeData(0x00);
    writeData(0x22);
    writeData(0x80);
    writeData(0x40);
    writeCommand(0xB1);
    writeData(0xB0);
    writeData(0x11);
    writeCommand(0xB6);
    writeData(0x02);
    writeData(0x02);
    writeData(0x3B);
    writeCommand(0xB7);
    writeData(0xC6);
    writeCommand(0x3A);
    writeData(0x55);
    writeCommand(0x36);
    writeData(0x08);
    writeCommand(0x21);
    delay(50);
    writeCommand(0x29);
    delay(100);
}

void fillScreen(uint16_t color)
{
    uint8_t colorHigh = color >> 8;
    uint8_t colorLow = color & 0xFF;
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2A);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(0x00);
    SPI.transfer(0x00);
    SPI.transfer(0x01);
    SPI.transfer(0x3F);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2B);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(0x00);
    SPI.transfer(0x00);
    SPI.transfer(0x01);
    SPI.transfer(0xDF);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2C);
    digitalWrite(TFT_DC, HIGH);
    uint32_t totalPixels = (uint32_t)TFT_WIDTH * TFT_HEIGHT;
    for (uint32_t i = 0; i < totalPixels; i++)
    {
        SPI.transfer(colorHigh);
        SPI.transfer(colorLow);
    }
    digitalWrite(TFT_CS, HIGH);
}

void drawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= TFT_WIDTH || y >= TFT_HEIGHT)
        return;
    uint8_t colorHigh = color >> 8;
    uint8_t colorLow = color & 0xFF;
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2A);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(x >> 8);
    SPI.transfer(x & 0xFF);
    SPI.transfer(x >> 8);
    SPI.transfer(x & 0xFF);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2B);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(y >> 8);
    SPI.transfer(y & 0xFF);
    SPI.transfer(y >> 8);
    SPI.transfer(y & 0xFF);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2C);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(colorHigh);
    SPI.transfer(colorLow);
    digitalWrite(TFT_CS, HIGH);
}

void drawChar(uint16_t x, uint16_t y, char c, uint16_t color, uint8_t size)
{
    if (c < 32 || c > 126)
        return;
    const uint8_t *bitmap = font[c - 32];
    for (uint8_t col = 0; col < 5; col++)
    {
        uint8_t line = bitmap[col];
        for (uint8_t row = 0; row < 8; row++)
        {
            if (line & 0x80)
            {
                for (uint8_t sx = 0; sx < size; sx++)
                {
                    for (uint8_t sy = 0; sy < size; sy++)
                    {
                        drawPixel(x + (col * size) + sx, y + (row * size) + sy, color);
                    }
                }
            }
            line <<= 1;
        }
    }
}

void drawString(uint16_t x, uint16_t y, const String &text, uint16_t color, uint8_t size)
{
    uint16_t cursorX = x;
    for (uint16_t i = 0; i < text.length(); i++)
    {
        char c = text[i];
        if (c >= 32 && c <= 126)
        {
            drawChar(cursorX, y, c, color, size);
            cursorX += 6 * size;
        }
    }
}

void drawStringCenter(uint16_t y, const String &text, uint16_t color, uint8_t size)
{
    uint16_t textWidth = text.length() * 6 * size;
    uint16_t x = (TFT_WIDTH - textWidth) / 2;
    drawString(x, y, text, color, size);
}

void drawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= TFT_WIDTH || y >= TFT_HEIGHT)
        return;
    if (x + w > TFT_WIDTH)
        w = TFT_WIDTH - x;
    if (y + h > TFT_HEIGHT)
        h = TFT_HEIGHT - y;
    uint8_t colorHigh = color >> 8;
    uint8_t colorLow = color & 0xFF;
    uint16_t x2 = x + w - 1;
    uint16_t y2 = y + h - 1;
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2A);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(x >> 8);
    SPI.transfer(x & 0xFF);
    SPI.transfer(x2 >> 8);
    SPI.transfer(x2 & 0xFF);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2B);
    digitalWrite(TFT_DC, HIGH);
    SPI.transfer(y >> 8);
    SPI.transfer(y & 0xFF);
    SPI.transfer(y2 >> 8);
    SPI.transfer(y2 & 0xFF);
    digitalWrite(TFT_DC, LOW);
    SPI.transfer(0x2C);
    digitalWrite(TFT_DC, HIGH);
    uint32_t pixelCount = (uint32_t)w * h;
    for (uint32_t i = 0; i < pixelCount; i++)
    {
        SPI.transfer(colorHigh);
        SPI.transfer(colorLow);
    }
    digitalWrite(TFT_CS, HIGH);
}

void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) { drawRect(x, y, w, h, color); }

void drawRectOutline(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color, uint8_t thickness)
{
    for (uint8_t t = 0; t < thickness; t++)
    {
        drawRect(x + t, y + t, w - (t * 2), 1, color);
        drawRect(x + t, y + h - 1 - t, w - (t * 2), 1, color);
        drawRect(x + t, y + t, 1, h - (t * 2), color);
        drawRect(x + w - 1 - t, y + t, 1, h - (t * 2), color);
    }
}

void drawTopBar(const String &timeStr, uint32_t uptimeSec, DateTime &dt)
{
    static String lastTimeStr = "";
    static uint32_t lastUptimeMin = 0;

    uint32_t currentUptimeMin = uptimeSec / 60;
    bool timeChanged = (timeStr != lastTimeStr);
    bool uptimeMinChanged = (currentUptimeMin != lastUptimeMin);

    if (timeChanged || uptimeMinChanged)
    {
        fillRect(0, 0, TFT_WIDTH, 40, GREY);

        if (timeChanged)
        {
            drawString(10, 8, timeStr, WHITE, 3);
            lastTimeStr = timeStr;
        }

        if (uptimeMinChanged)
        {
            uint32_t hours = uptimeSec / 3600;
            uint32_t mins = (uptimeSec % 3600) / 60;
            char buf[32];
            snprintf(buf, sizeof(buf), "%dh %dm", hours, mins);
            uint16_t uptimeWidth = strlen(buf) * 6 * 2;
            fillRect(TFT_WIDTH - 100, 12, 100, 16, GREY);
            drawString(TFT_WIDTH - uptimeWidth - 10, 12, String(buf), WHITE, 2);
            lastUptimeMin = currentUptimeMin;
        }
    }
}

void drawStatusBar(const String &status)
{
    static String lastStatus = "";

    if (status != lastStatus)
    {
        uint16_t barColor = (status == "Mining") ? MINING_GREEN : ERROR_RED;
        fillRect(0, 40, TFT_WIDTH, 35, barColor);

        uint16_t textWidth = status.length() * 6 * 2;
        drawString((TFT_WIDTH - textWidth) / 2, 50, status, BLACK, 2);
        lastStatus = status;
    }
}

void drawWorkerBox(uint8_t slot, bool active, uint8_t workerId)
{
    static uint8_t lastWorkerIds[10] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    static bool lastActive[10] = {false, false, false, false, false, false, false, false, false, false};

    bool changed = (active != lastActive[slot]) || (workerId != lastWorkerIds[slot]);

    if (!changed)
        return;

    uint8_t row = slot / 5;
    uint8_t col = slot % 5;

    uint16_t totalGridWidth = (5 * 58) + (4 * 4);
    uint16_t xOffset = (TFT_WIDTH - totalGridWidth) / 2;

    uint16_t x = xOffset + (col * 62);
    uint16_t y = 85 + (row * 55);
    uint16_t w = 58;
    uint16_t h = 50;

    if (active)
    {
        fillRect(x, y, w, h, MINING_GREEN);
        drawRectOutline(x, y, w, h, MINING_GREEN, 2);
        char buf[8];
        snprintf(buf, sizeof(buf), "%d", workerId);
        uint16_t textX = x + (w - (strlen(buf) * 18)) / 2;
        drawString(textX, y + 15, String(buf), BLACK, 3);
    }
    else
    {
        fillRect(x, y, w, h, GREY);
        drawRectOutline(x, y, w, h, ERROR_RED, 2);
    }

    lastActive[slot] = active;
    lastWorkerIds[slot] = workerId;
}

void drawHashrateBox(float totalHashrate)
{
    static float lastHashrate = -1;

    if (abs(totalHashrate - lastHashrate) < 0.1f && lastHashrate >= 0)
        return;

    uint16_t y = 205;
    fillRect(10, y, 300, 95, GREY);
    drawStringCenter(y + 10, "HASHRATE", WHITE, 2);

    uint16_t valColor;
    if (totalHashrate <= 0)
        valColor = ERROR_RED;
    else if (totalHashrate < 100.0)
        valColor = YELLOW;
    else
        valColor = MINING_GREEN;

    char buf[32];
    snprintf(buf, sizeof(buf), "%.1f KH/s", totalHashrate);
    drawStringCenter(y + 45, String(buf), valColor, 3);

    lastHashrate = totalHashrate;
}

void drawBottomBar(float acc, float diff)
{
    static float lastAcc = -1;
    static float lastDiff = -1;

    if (acc == lastAcc && diff == lastDiff)
        return;

    // ✅ CHANGED: Bottom bar is now GREY instead of BLUE
    fillRect(0, TFT_HEIGHT - 40, TFT_WIDTH, 40, GREY);

    char accBuf[20];
    snprintf(accBuf, sizeof(accBuf), "Acc: %.1f%%", acc);
    drawString(10, TFT_HEIGHT - 32, String(accBuf), WHITE, 2);

    char diffBuf[32];
    if (diff >= 100)
        snprintf(diffBuf, sizeof(diffBuf), "D: %.0f", diff);
    else
        snprintf(diffBuf, sizeof(diffBuf), "D: %.4f", diff);

    uint16_t diffWidth = strlen(diffBuf) * 6 * 2;
    drawString(TFT_WIDTH - diffWidth - 10, TFT_HEIGHT - 32, String(diffBuf), CYAN, 2);

    lastAcc = acc;
    lastDiff = diff;
}

void initDisplay()
{
    Serial.println("[Display] ST7796 Starting...");
    TCA.pinMode(TFT_RST_PIN, OUTPUT);
    if (TFT_BL_PIN != -1)
    {
        pinMode(TFT_BL_PIN, OUTPUT);
        digitalWrite(TFT_BL_PIN, HIGH);
    }
    SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
    pinMode(TFT_CS, OUTPUT);
    pinMode(TFT_DC, OUTPUT);
    digitalWrite(TFT_CS, HIGH);
    digitalWrite(TFT_DC, HIGH);
    TCA.digitalWrite(TFT_RST_PIN, HIGH);
    delay(10);
    TCA.digitalWrite(TFT_RST_PIN, LOW);
    delay(10);
    TCA.digitalWrite(TFT_RST_PIN, HIGH);
    delay(200);
    displayInit();
    fillScreen(BLACK);
    drawStringCenter(200, "ESP32 MINING MASTER", WHITE, 2);
    delay(2000);
    fillScreen(BLACK);

    lastWorkers = -1;
    lastHashrate = -1;
    lastStatus = "";
    lastDiff = -1;
    lastAcc = -1;
    lastUptimeMin = 0;
    lastSecond = 255;
    for (uint8_t i = 0; i < 10; i++)
    {
        lastWorkerIds[i] = 255;
    }
    lastTimeStr = "";
    lastUptimeSec = 0;
}

void updateUI(int workerCount, float totalHashrate, float diff,
              uint32_t uptimeSec, String status, float acc,
              DateTime &rtcTime, const uint8_t *workerIds, uint8_t workerCountArr)
{
    int displayHour = rtcTime.hour;
    if (!isDST(rtcTime.day, rtcTime.month, rtcTime.weekday))
    {
        displayHour -= 1;
        if (displayHour < 0)
            displayHour = 23;
    }

    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", displayHour, rtcTime.minute, rtcTime.second);
    String currentTimeStr = String(timeBuf);

    drawTopBar(currentTimeStr, uptimeSec, rtcTime);
    drawStatusBar(status);

    for (uint8_t i = 0; i < 10; i++)
    {
        bool active = false;
        uint8_t wId = 0;
        for (uint8_t j = 0; j < workerCountArr; j++)
        {
            if (workerIds[j] == i)
            {
                active = true;
                wId = i;
                break;
            }
        }
        drawWorkerBox(i, active, wId);
    }

    drawHashrateBox(totalHashrate);
    drawBottomBar(acc, diff);
}
#endif
