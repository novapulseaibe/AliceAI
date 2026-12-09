#pragma once
#include <cstdint>
#include "core/sync_report.h"
#include "hal/config.h"

// Connects to the strongest visible network among the saved ones. False after timeoutMs or if none is visible.
bool wifiConnectKnown(uint32_t timeoutMs);
WifiResult wifiLastResult();   // why the last wifiConnectKnown() ended the way it did
void wifiOff();
