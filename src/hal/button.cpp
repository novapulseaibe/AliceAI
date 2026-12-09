#include "hal/button.h"
#include <Arduino.h>
#include "hal/pins.h"

static volatile bool pressed[2] = {false, false};
static volatile uint32_t lastEdgeMs[2] = {0, 0};

static void IRAM_ATTR latch(int i) {
    uint32_t now = millis();
    if (now - lastEdgeMs[i] > 60) pressed[i] = true;   // contact bounce
    lastEdgeMs[i] = now;
}
static void IRAM_ATTR onBoot() { latch(0); }
static void IRAM_ATTR onPower() { latch(1); }

static bool pwrIdleHigh = true;
void buttonInit() {
    pinMode(PIN_BOOT, INPUT_PULLUP);
    pinMode(PIN_PWR_BTN, INPUT_PULLUP);
    delay(2);
    pwrIdleHigh = digitalRead(PIN_PWR_BTN);
}
bool buttonPowerIdleHigh() { return pwrIdleHigh; }
bool buttonDown(Button b) {
    return b == Button::Boot ? digitalRead(PIN_BOOT) == LOW : (bool)digitalRead(PIN_PWR_BTN) != pwrIdleHigh;
}

// A pressed button pulls the pin low on BOOT. For PWR the idle level is read first: if the board holds the pin
// high, a press is a falling edge, otherwise a rising one.
static void attach(int pin, void (*isr)()) {
    pinMode(pin, INPUT_PULLUP);
    bool idleHigh = pin == PIN_PWR_BTN ? pwrIdleHigh : true;
    attachInterrupt(digitalPinToInterrupt(pin), isr, idleHigh ? FALLING : RISING);
}

void buttonStart() {
    pressed[0] = pressed[1] = false;
    attach(PIN_BOOT, onBoot);
    attach(PIN_PWR_BTN, onPower);
}

void buttonStop() {
    detachInterrupt(digitalPinToInterrupt(PIN_BOOT));
    detachInterrupt(digitalPinToInterrupt(PIN_PWR_BTN));
}

bool buttonPressed(Button b) {
    bool p = pressed[(int)b];
    pressed[(int)b] = false;
    return p;
}
