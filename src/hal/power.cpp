// Power management.
//
// Sleep mode: LIGHT sleep. The spec puts latency before battery (tap -> recording start under ~1 s). Light sleep keeps
// RAM, PSRAM and peripheral state, so a wake is immediate and there is no re-init. Deep sleep would reboot, remount the SD
// card and re-init codec and display (several seconds); it was not tried.
// Wake sources: FT6336 INT (GPIO21, low while a finger is down) and BOOT (GPIO0, low when pressed).
//
// NOT MEASURED YET (no current meter during development): sleep current, and the autonomy estimate at 5 ideas/day.
// To fill in: put a USB power meter on the board with the battery disconnected, note the idle-in-sleep current (mA),
// then autonomy_days ~= battery_mAh / (sleep_mA * 24 + 5 * ~(recording_s / 3600) * active_mA).
// USB-Serial/JTAG stops in light sleep: touch the screen to wake the board before flashing it.
#include "hal/power.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "core/battery.h"
#include "hal/button.h"
#include "hal/pins.h"

uint16_t batteryMillivolts() {
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_VBAT_ADC);
    return (uint16_t)(sum / 8 * 2);
}

bool batteryLow() {
    uint16_t mv = batteryMillivolts();
    return mv >= 2500 && batteryPercent(mv) < 15;   // below 2.5 V there is no battery behind the divider
}

bool sleepUntilWake(uint32_t timerSec) {
    gpio_wakeup_enable((gpio_num_t)PIN_TP_INT, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable((gpio_num_t)PIN_BOOT, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_enable_timer_wakeup((uint64_t)timerSec * 1000000ULL);
    Serial.flush();
    esp_light_sleep_start();
    bool user = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER;
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);   // must not end the two-button sleep
    return user;
}

static void waitReleased() {
    uint32_t t = millis();
    while ((buttonDown(Button::Boot) || buttonDown(Button::Power)) && millis() - t < 10000) delay(10);
    delay(60);   // contact bounce
}

// Either button wakes the CPU (level wake-up); it is only a real wake when the other one is down within a second,
// otherwise a single bump goes back to sleep. Both must be released before sleeping again or the level wakes it at once.
void sleepUntilBothButtons() {
    for (;;) {
        waitReleased();
        gpio_wakeup_disable((gpio_num_t)PIN_TP_INT);
        gpio_wakeup_enable((gpio_num_t)PIN_BOOT, GPIO_INTR_LOW_LEVEL);
        gpio_wakeup_enable((gpio_num_t)PIN_PWR_BTN, buttonPowerIdleHigh() ? GPIO_INTR_LOW_LEVEL : GPIO_INTR_HIGH_LEVEL);
        esp_sleep_enable_gpio_wakeup();
        Serial.flush();
        esp_light_sleep_start();
        uint32_t t = millis();
        while (millis() - t < 1000) {
            if (buttonDown(Button::Boot) && buttonDown(Button::Power)) {
                gpio_wakeup_disable((gpio_num_t)PIN_PWR_BTN);
                waitReleased();
                return;
            }
            delay(10);
        }
    }
}
