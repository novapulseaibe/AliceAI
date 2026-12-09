#pragma once

// The two side buttons: BOOT (GPIO0, upper) and PWR (GPIO18, lower). A pin interrupt latches each press, so one
// that lands while the e-paper is refreshing (~0.4 s) is not lost. Attached only while a screen needs them: BOOT
// also wakes the board from light sleep, and that wake-up must not find an interrupt handler on it.
enum class Button { Boot, Power };

void buttonInit();                  // once at boot, buttons released: learns the idle level of PWR
bool buttonDown(Button b);          // polled: is it held right now
bool buttonPowerIdleHigh();         // PWR idle level (a press is the opposite level)
void buttonStart();                 // attach both and clear any stale press
void buttonStop();                  // detach both
bool buttonPressed(Button b);       // true once per press since the last call
