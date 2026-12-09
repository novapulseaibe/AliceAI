#pragma once
#include <string>
#include <vector>

// Device settings, stored in NVS (never in the firmware image, never on the SD card).
struct WifiNet { std::string ssid, pass; };
struct Config {
    std::vector<WifiNet> nets;      // up to kMaxNets, tried strongest first
    std::string url;                // https://.../webhook/aliceai
    std::string token;              // per-device bearer token for the webhook
    std::string viewerPass;         // HTTP Basic password for the local viewer
    std::string tz;                 // POSIX TZ string, empty = firmware default
    std::string openaiKey;          // set = no server: the device calls OpenAI itself (url/token unused)
};
constexpr int kMaxNets = 5;

Config configLoad();
bool configSave(const Config& c);
bool configComplete();              // >= 1 network, and an OpenAI key or a valid server URL + token
