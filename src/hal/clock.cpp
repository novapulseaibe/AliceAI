#include "hal/clock.h"
#include <Arduino.h>
#include <string>
#include <esp_sntp.h>
#include <sys/time.h>
#include "core/rtc.h"
#include "hal/i2c_bus.h"
#include "hal/pins.h"

static const time_t kMinValidEpoch = 1700000000;
static i2c_master_dev_handle_t rtcDev = nullptr;

static bool rtcOpen() {
    if (rtcDev) return true;
    i2c_master_bus_handle_t bus = i2cBus();
    if (!bus) return false;
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = I2C_ADDR_RTC;
    cfg.scl_speed_hz = 100000;
    return i2c_master_bus_add_device(bus, &cfg, &rtcDev) == ESP_OK;
}

void clockInit(const char* tz) {
    setenv("TZ", tz, 1);
    tzset();
    uint8_t r[7];
    uint8_t reg = 0x04;  // seconds .. year
    time_t t;
    if (rtcOpen() && i2c_master_transmit_receive(rtcDev, &reg, 1, r, 7, 50) == ESP_OK && rtcDecode(r, t) &&
        t >= kMinValidEpoch) {
        struct timeval tv = {t, 0};
        settimeofday(&tv, nullptr);
    }
}

time_t clockNow() {
    time_t t = time(nullptr);
    return t >= kMinValidEpoch ? t : 0;
}

bool clockSyncNtp() {
    const char* tz = getenv("TZ");
    std::string keep = tz ? tz : "";
    configTime(0, 0, "pool.ntp.org", "time.google.com");  // resets TZ to UTC: restore it below
    setenv("TZ", keep.c_str(), 1);
    tzset();
    uint32_t t0 = millis();
    // wait for a real NTP answer: a clock that is already valid (from the RTC) must not be written back unchanged
    while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED && millis() - t0 < 10000) delay(100);
    if (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) return false;
    time_t now = clockNow();
    if (now == 0) return false;
    if (rtcOpen()) {
        uint8_t w[8] = {0x04};
        rtcEncode(now, w + 1);  // writing seconds with bit 7 = 0 also clears the oscillator-stop flag
        i2c_master_transmit(rtcDev, w, sizeof w, 50);
    }
    return true;
}
