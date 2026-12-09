#pragma once
// Waveshare ESP32-S3-Touch-ePaper-1.54 (V2: ESP32-S3-PICO-1-N8R8).
// Sources, official repo https://github.com/waveshareteam/ESP32-S3-ePaper-1.54 :
//   02_Example/Arduino/{12_FT6336_Test,08_Audio_Test,04_SD_Card,01_ADC_Test}  (user_config.h, board_cfg.h, sdcard_bsp.cpp, adc_bsp.cpp)
//   02_Example/ESP-IDF/V2/08_Audio_Test/main/user_config.h  (GPIO identical to the Arduino examples)

// e-paper (SPI2)
constexpr int PIN_EPD_DC = 10, PIN_EPD_CS = 11, PIN_EPD_SCK = 12, PIN_EPD_MOSI = 13;
constexpr int PIN_EPD_RST = 9, PIN_EPD_BUSY = 8;

// power rails: EPD and audio are ACTIVE LOW (0 = on); VBAT latch is active high (1 = stay powered on battery)
constexpr int PIN_EPD_PWR = 6, PIN_AUDIO_PWR = 42, PIN_VBAT_PWR = 17;

// buttons (BOOT also wakes from sleep)
constexpr int PIN_BOOT = 0, PIN_PWR_BTN = 18;

// shared I2C bus: FT6336 touch (0x38), PCF85063 RTC (0x51), SHTC3 (0x70), ES8311 codec (0x18)
constexpr int PIN_I2C_SDA = 47, PIN_I2C_SCL = 48;
constexpr uint8_t I2C_ADDR_FT6336 = 0x38, I2C_ADDR_RTC = 0x51, I2C_ADDR_ES8311 = 0x18;
constexpr int PIN_TP_INT = 21, PIN_TP_RST = 7;

// audio: I2S to ES8311 (MCLK required), power amplifier enable
constexpr int PIN_I2S_BCLK = 15, PIN_I2S_WS = 38, PIN_I2S_DOUT = 45, PIN_I2S_DIN = 16, PIN_I2S_MCLK = 14;
constexpr int PIN_PA_ENABLE = 46;

// microSD, SDMMC 1-bit
constexpr int PIN_SD_CLK = 39, PIN_SD_CMD = 41, PIN_SD_D0 = 40;

// battery voltage: ADC1 channel 3 (GPIO4) through a /2 divider
constexpr int PIN_VBAT_ADC = 4;

constexpr int EPD_W = 200, EPD_H = 200;
