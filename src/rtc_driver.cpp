#ifdef RTC_SYNC_ENABLED
#include "rtc_driver.h"
#include <WiFi.h>
#include <Arduino.h>
#include <time.h>

RTC_Driver RTC;

RTC_Driver::RTC_Driver() : _addr(PCF_ADDR)
{
}

bool RTC_Driver::begin(uint8_t sda, uint8_t scl)
{
    // Wire already initialized by TCA.begin() - don't call Wire.begin() again
    delay(10);

    Wire.beginTransmission(_addr);
    if (Wire.endTransmission() != 0)
    {
        Serial.printf("[RTC] PCF85063 not found at 0x%02X\n", _addr);
        return false;
    }

    writeRegister(PCF_CONTROL_1, 0x00);

    Serial.printf("[RTC] PCF85063 initialized at 0x%02X\n", _addr);
    return true;
}

uint8_t RTC_Driver::readRegister(uint8_t reg)
{
    Wire.beginTransmission(_addr);
    Wire.write(reg);
    Wire.endTransmission();
    Wire.requestFrom(_addr, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}

void RTC_Driver::writeRegister(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(_addr);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
}

uint8_t RTC_Driver::decToBcd(uint8_t val)
{
    return ((val / 10) * 16) + (val % 10);
}

uint8_t RTC_Driver::bcdToDec(uint8_t val)
{
    return ((val / 16) * 10) + (val % 16);
}

DateTime RTC_Driver::getDateTime()
{
    DateTime dt;

    Wire.beginTransmission(_addr);
    Wire.write(PCF_SECONDS);
    Wire.endTransmission();
    Wire.requestFrom(_addr, (uint8_t)7);

    if (Wire.available() >= 7)
    {
        dt.second = bcdToDec(Wire.read() & 0x7F);
        dt.minute = bcdToDec(Wire.read() & 0x7F);
        dt.hour = bcdToDec(Wire.read() & 0x3F);
        dt.day = bcdToDec(Wire.read() & 0x3F);
        dt.weekday = Wire.read() & 0x07;
        dt.month = bcdToDec(Wire.read() & 0x1F);
        dt.year = bcdToDec(Wire.read()) + 2000;
    }
    else
    {
        dt.second = 0;
        dt.minute = 0;
        dt.hour = 0;
        dt.day = 1;
        dt.weekday = 0;
        dt.month = 1;
        dt.year = 2024;
    }

    return dt;
}

String RTC_Driver::getLocalTime12H(const char *tzConfig)
{
    DateTime dt = getDateTime(); // Get UTC from hardware

    struct tm tm_utc;
    tm_utc.tm_year = dt.year - 1900;
    tm_utc.tm_mon = dt.month - 1;
    tm_utc.tm_mday = dt.day;
    tm_utc.tm_hour = dt.hour + 1;
    tm_utc.tm_min = dt.minute;
    tm_utc.tm_sec = dt.second;
    tm_utc.tm_isdst = 0;

    time_t t = mktime(&tm_utc); // Convert to time_t

    // Apply the timezone rules (including DST)
    setenv("TZ", tzConfig, 1);
    tzset();

    struct tm *local_tm = localtime(&t);

    // Format for 12-hour time: %I is 12-hr, %M is mins, %p is AM/PM
    char buffer[32];
    strftime(buffer, sizeof(buffer), "%I:%M:%S %p", local_tm);

    return String(buffer);
}

void RTC_Driver::setDateTime(const DateTime &dt)
{
    Wire.beginTransmission(_addr);
    Wire.write(PCF_SECONDS);
    Wire.write(decToBcd(dt.second));
    Wire.write(decToBcd(dt.minute));
    Wire.write(decToBcd(dt.hour));
    Wire.write(decToBcd(dt.day));
    Wire.write(dt.weekday & 0x07);
    Wire.write(decToBcd(dt.month));
    Wire.write(decToBcd(dt.year - 2000));
    Wire.endTransmission();
}

void RTC_Driver::setDateTime(uint16_t year, uint8_t month, uint8_t day,
                             uint8_t hour, uint8_t minute, uint8_t second)
{
    DateTime dt;
    dt.year = year;
    dt.month = month;
    dt.day = day;
    dt.hour = hour;
    dt.minute = minute;
    dt.second = second;
    dt.weekday = 0;
    setDateTime(dt);
}

void RTC_Driver::syncFromNTP()
{
    // Sync to UTC (0 offset) to keep the hardware clock consistent
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");

    struct tm timeinfo;
    int retry = 0;
    while (!getLocalTime(&timeinfo) && retry < 10)
    {
        delay(500);
        retry++;
    }

    if (retry < 10)
    {
        DateTime dt;
        dt.year = timeinfo.tm_year + 1900;
        dt.month = timeinfo.tm_mon + 1;
        dt.day = timeinfo.tm_mday;
        dt.hour = timeinfo.tm_hour;
        dt.minute = timeinfo.tm_min;
        dt.second = timeinfo.tm_sec;
        setDateTime(dt);
        Serial.printf("[RTC] Synced (UTC) from NTP: %s\n", dt.toString().c_str());
    }
    else
    {
        Serial.println("[RTC] NTP sync failed");
    }
}

void RTC_Driver::syncFromSystem()
{
    time_t now = time(nullptr);
    struct tm timeinfo;
    gmtime_r(&now, &timeinfo); // Use UTC for system sync

    DateTime dt;
    dt.year = timeinfo.tm_year + 1900;
    dt.month = timeinfo.tm_mon + 1;
    dt.day = timeinfo.tm_mday;
    dt.hour = timeinfo.tm_hour;
    dt.minute = timeinfo.tm_min;
    dt.second = timeinfo.tm_sec;
    setDateTime(dt);
}

bool RTC_Driver::isRunning()
{
    uint8_t ctrl = readRegister(PCF_CONTROL_1);
    return !(ctrl & 0x08);
}

void RTC_Driver::stop()
{
    uint8_t ctrl = readRegister(PCF_CONTROL_1);
    writeRegister(PCF_CONTROL_1, ctrl | 0x08);
}

void RTC_Driver::start()
{
    uint8_t ctrl = readRegister(PCF_CONTROL_1);
    writeRegister(PCF_CONTROL_1, ctrl & ~0x08);
}

void RTC_Driver::setAlarm(uint8_t hour, uint8_t minute)
{
    // PCF85063 alarm implementation if needed
}

void RTC_Driver::enableAlarm()
{
    uint8_t ctrl = readRegister(PCF_CONTROL_2);
    writeRegister(PCF_CONTROL_2, ctrl | 0x02);
}

void RTC_Driver::disableAlarm()
{
    uint8_t ctrl = readRegister(PCF_CONTROL_2);
    writeRegister(PCF_CONTROL_2, ctrl & ~0x02);
}
#endif