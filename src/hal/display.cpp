#include "hal/display.h"
#include <Arduino.h>
#include <SPI.h>
#include <Fonts/FreeSansBold12pt7b.h>

EpdPanel epd(GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

bool displayInit() {
    pinMode(PIN_EPD_PWR, OUTPUT);
    digitalWrite(PIN_EPD_PWR, LOW);  // active low: panel rail on
    delay(10);
    SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
    epd.epd2.selectSPI(SPI, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    epd.init(115200, true, 2, false);
    epd.setRotation(0);
    return true;
}

void displayShowText(const char* line) {
    epd.setFullWindow();
    epd.firstPage();
    do {
        epd.fillScreen(GxEPD_WHITE);
        epd.setFont(&FreeSansBold12pt7b);
        epd.setTextColor(GxEPD_BLACK);
        epd.setCursor(8, 40);
        epd.print(line);
    } while (epd.nextPage());
}
