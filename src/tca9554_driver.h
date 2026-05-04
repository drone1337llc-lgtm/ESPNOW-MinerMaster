#ifdef HAS_SCREEN
#ifndef TCA9554_DRIVER_H
#define TCA9554_DRIVER_H

#include <Wire.h>
#include "boards.h"

// TCA9554 Register addresses
#define TCA9554_INPUT_PORT 0x00
#define TCA9554_OUTPUT_PORT 0x01
#define TCA9554_INVERT_PORT 0x02
#define TCA9554_CONFIG_PORT 0x03

class TCA9554_Driver
{
public:
    TCA9554_Driver(uint8_t addr = TCA9554_ADDR);

    bool begin(uint8_t sda = I2C_SDA_PIN, uint8_t scl = I2C_SCL_PIN);

    // Pin Control
    void pinMode(uint8_t pin, uint8_t mode);
    void digitalWrite(uint8_t pin, uint8_t value);
    uint8_t digitalRead(uint8_t pin);

    // Port Control
    void writePort(uint8_t value);
    uint8_t readPort();

    // LCD Control
    void lcdReset(bool state);
    void touchReset(bool state);
    void audioEnable(bool state);

    // Backlight Control
    void setBacklight(uint8_t brightness);

private:
    uint8_t _addr;
    uint8_t _outputState;
    uint8_t _configState;

    bool writeRegister(uint8_t reg, uint8_t value);
    uint8_t readRegister(uint8_t reg);
};

extern TCA9554_Driver TCA;

#endif
#endif