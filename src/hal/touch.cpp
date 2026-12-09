#include "hal/touch.h"
#include <Arduino.h>
#include "hal/i2c_bus.h"
#include "hal/pins.h"

static i2c_master_dev_handle_t dev = nullptr;

static bool readRegs(uint8_t reg, uint8_t* buf, size_t n) {
    if (!dev) return false;
    return i2c_master_transmit_receive(dev, &reg, 1, buf, n, 50) == ESP_OK;
}

bool touchInit() {
    pinMode(PIN_TP_RST, OUTPUT);
    digitalWrite(PIN_TP_RST, HIGH); delay(20);
    digitalWrite(PIN_TP_RST, LOW);  delay(20);
    digitalWrite(PIN_TP_RST, HIGH); delay(100);

    i2c_master_bus_handle_t bus = i2cBus();
    if (!bus) return false;
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = I2C_ADDR_FT6336;
    cfg.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) return false;
    uint8_t n;
    return readRegs(0x02, &n, 1);  // number of touch points; any answer means the chip is there
}

TouchPoint touchRead() {
    uint8_t n = 0;
    if (!readRegs(0x02, &n, 1) || (n & 0x0F) == 0) return {false, 0, 0};
    uint8_t b[4];
    if (!readRegs(0x03, b, 4)) return {false, 0, 0};
    int16_t x = ((b[0] & 0x0F) << 8) | b[1];
    int16_t y = ((b[2] & 0x0F) << 8) | b[3];
    if (x > EPD_W - 1) x = EPD_W - 1;
    if (y > EPD_H - 1) y = EPD_H - 1;
    return {true, x, y};
}
