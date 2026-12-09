#include "net/wifi_mgr.h"
#include <Arduino.h>
#include <WiFi.h>

static WifiResult lastResult = WifiResult::Ok;
WifiResult wifiLastResult() { return lastResult; }

bool wifiConnectKnown(uint32_t timeoutMs) {
    Config c = configLoad();
    if (c.nets.empty()) { lastResult = WifiResult::NoneSaved; return false; }
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    const WifiNet* best = nullptr;
    int bestRssi = -1000;
    for (int i = 0; i < n; i++) {
        for (const auto& net : c.nets) {
            if (net.ssid == WiFi.SSID(i).c_str() && WiFi.RSSI(i) > bestRssi) { best = &net; bestRssi = WiFi.RSSI(i); }
        }
    }
    WiFi.scanDelete();
    if (!best) { lastResult = WifiResult::NotFound; wifiOff(); return false; }
    WiFi.begin(best->ssid.c_str(), best->pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(100);
    if (WiFi.status() == WL_CONNECTED) { lastResult = WifiResult::Ok; return true; }
    lastResult = WifiResult::JoinFailed;
    wifiOff();
    return false;
}

void wifiOff() {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
}
