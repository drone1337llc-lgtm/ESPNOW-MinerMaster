#ifdef HAS_SCREEN
#include "tca9554_driver.h"
#include <Arduino.h>

TCA9554_Driver TCA(TCA9554_ADDR);

TCA9554_Driver::TCA9554_Driver(uint8_t addr)
    : _addr(addr), _outputState(0), _configState(0)
{
}

bool TCA9554_Driver::begin(uint8_t sda, uint8_t scl)
{
    Wire.begin(sda, scl);
    delay(10);

    Wire.beginTransmission(_addr);
    if (Wire.endTransmission() != 0)
    {
        Serial.printf("[TCA9554] Not found at 0x%02X\n", _addr);
        return false;
    }

    // Initialize all pins as output by default
    writeRegister(TCA9554_CONFIG_PORT, 0x00);
    _configState = 0x00;

    // Set initial output state
    writeRegister(TCA9554_OUTPUT_PORT, 0x00);
    _outputState = 0x00;

    Serial.printf("[TCA9554] Initialized at 0x%02X\n", _addr);
    return true;
}

bool TCA9554_Driver::writeRegister(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(_addr);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

uint8_t TCA9554_Driver::readRegister(uint8_t reg)
{
    Wire.beginTransmission(_addr);
    Wire.write(reg);
    Wire.endTransmission();
    Wire.requestFrom(_addr, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}

void TCA9554_Driver::pinMode(uint8_t pin, uint8_t mode)
{
    if (pin > 7)
        return;

    if (mode == OUTPUT)
    {
        _configState &= ~(1 << pin);
    }
    else
    {
        _configState |= (1 << pin);
    }
    writeRegister(TCA9554_CONFIG_PORT, _configState);
}

void TCA9554_Driver::digitalWrite(uint8_t pin, uint8_t value)
{
    if (pin > 7)
        return;

    if (value == HIGH)
    {
        _outputState |= (1 << pin);
    }
    else
    {
        _outputState &= ~(1 << pin);
    }
    writeRegister(TCA9554_OUTPUT_PORT, _outputState);
}

uint8_t TCA9554_Driver::digitalRead(uint8_t pin)
{
    if (pin > 7)
        return 0;
    uint8_t port = readRegister(TCA9554_INPUT_PORT);
    return (port >> pin) & 0x01;
}

void TCA9554_Driver::writePort(uint8_t value)
{
    _outputState = value;
    writeRegister(TCA9554_OUTPUT_PORT, value);
}

uint8_t TCA9554_Driver::readPort()
{
    return readRegister(TCA9554_INPUT_PORT);
}

void TCA9554_Driver::lcdReset(bool state)
{
    pinMode(TCA_LCD_RST, OUTPUT);
    digitalWrite(TCA_LCD_RST, state ? HIGH : LOW);
}

void TCA9554_Driver::touchReset(bool state)
{
    pinMode(TCA_TOUCH_RST, OUTPUT);
    digitalWrite(TCA_TOUCH_RST, state ? HIGH : LOW);
}

void TCA9554_Driver::audioEnable(bool state)
{
    pinMode(TCA_AUDIO_EN, OUTPUT);
    digitalWrite(TCA_AUDIO_EN, state ? HIGH : LOW);
}

void TCA9554_Driver::setBacklight(uint8_t brightness)
{
#ifdef TFT_BL_VIA_TCA
    digitalWrite(TCA_LCD_RST, brightness > 0 ? HIGH : LOW);
#else
    ledcWrite(TFT_BL_PIN, brightness);
#endif
}
#endif