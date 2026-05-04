#ifndef BOARDS_H
#define BOARDS_H

// Board selection is done via platformio.ini build_flags
// Don't redefine HAS_SCREEN here if it's passed via build_flags

#if defined(BOARD_WAVESHARE_35_LCD)
#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 320
#ifndef HAS_SCREEN
#define HAS_SCREEN true
#endif
#define DISPLAY_USE_TFT_ESPI

#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22

#define LCD_DC_PIN 27
#define LCD_CS_PIN 5
#define LCD_SCK_PIN 18
#define LCD_MOSI_PIN 23
#define LCD_MISO_PIN 19
#define LCD_RST_PIN 0 // TCA9554 Pin 0

#define SD_CS_PIN 15

#ifndef TCA9554_ADDR
#define TCA9554_ADDR 0x20
#endif
#define TCA_LCD_RST 0
#define TCA_TOUCH_RST 1
#define TCA_AUDIO_EN 2

#define TFT_BL_PIN 25
#define TFT_BL_VIA_TCA false

#define TOUCH_INT_PIN 37
#define TOUCH_RST_PIN -1

#define RTC_INT_PIN 39

#define HAS_BUTTONS true
#define BUTTON_PWR_PIN 36

#define ADC_PIN -1
#define ADC_POWER_PIN -1

#elif defined(BOARD_TTGO_T_DISPLAY)
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 135
#ifndef HAS_SCREEN
#define HAS_SCREEN true
#endif
#define TFT_BL_PIN 4
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22
#define ADC_PIN 34
#define ADC_POWER_PIN 14
#define HAS_BUTTONS true
#define BUTTON1_PIN 35
#define BUTTON2_PIN 0
#define DISPLAY_USE_TFT_ESPI

#elif defined(BOARD_ESP32DEV)
#define HAS_SCREEN false
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22

#else
#ifndef HAS_SCREEN
#define HAS_SCREEN false
#endif
#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22
#endif

#endif
