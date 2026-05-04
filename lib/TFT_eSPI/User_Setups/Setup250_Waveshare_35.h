// User Setup for Waveshare ESP32 Touch LCD 3.5"
// ST7796 Driver, 320x480

#define ST7796_DRIVER
#define TFT_WIDTH 320
#define TFT_HEIGHT 480

#define TFT_MISO 19
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS 5
#define TFT_DC 27
#define TFT_RST -1 // Controlled by TCA9554

#define TFT_BL 25 // Backlight

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8

#define SPI_FREQUENCY 40000000

// Touch settings
#define TOUCH_CS -1
