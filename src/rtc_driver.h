#ifdef RTC_SYNC_ENABLED
#ifndef RTC_DRIVER_H
#define RTC_DRIVER_H

#include <Wire.h>
#include <time.h>
#include "boards.h"

// PCF85063 Register Map (correct addresses)
#define PCF_SECONDS 0x04
#define PCF_MINUTES 0x05
#define PCF_HOURS 0x06
#define PCF_DAYS 0x07
#define PCF_WEEKDAYS 0x08
#define PCF_MONTHS 0x09
#define PCF_YEARS 0x0A
#define PCF_CONTROL_1 0x00
#define PCF_CONTROL_2 0x01
#define PCF_OFFSET 0x0E

#define PCF_ADDR 0x51

struct DateTime
{
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint16_t year;
    uint8_t weekday;

    String toString()
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                 year, month, day, hour, minute, second);
        return String(buf);
    }
};

class RTC_Driver
{
public:
    RTC_Driver();

    bool begin(uint8_t sda = I2C_SDA_PIN, uint8_t scl = I2C_SCL_PIN);
    String getLocalTime12H(const char *tzConfig);

    DateTime getDateTime();
    void setDateTime(const DateTime &dt);
    void setDateTime(uint16_t year, uint8_t month, uint8_t day,
                     uint8_t hour, uint8_t minute, uint8_t second);

    // NTP Sync
    void syncFromNTP();
    void syncFromSystem();

    // Alarm (if supported)
    void setAlarm(uint8_t hour, uint8_t minute);
    void enableAlarm();
    void disableAlarm();

    bool isRunning();
    void stop();
    void start();

private:
    uint8_t _addr;

    uint8_t readRegister(uint8_t reg);
    void writeRegister(uint8_t reg, uint8_t value);

    uint8_t decToBcd(uint8_t val);
    uint8_t bcdToDec(uint8_t val);
};

extern RTC_Driver RTC;

#endif
#endif