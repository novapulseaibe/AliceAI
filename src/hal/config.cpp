#include "hal/config.h"
#include <Preferences.h>
#include "core/http_util.h"

static const char* kNs = "aliceai";

Config configLoad() {
    Config c;
    Preferences p;
    if (!p.begin(kNs, true)) return c;
    for (int i = 0; i < kMaxNets; i++) {
        String ssid = p.getString(("s" + String(i)).c_str(), "");
        if (ssid.length() == 0) continue;
        c.nets.push_back({ssid.c_str(), p.getString(("p" + String(i)).c_str(), "").c_str()});
    }
    c.url = p.getString("url", "").c_str();
    c.token = p.getString("tok", "").c_str();
    c.viewerPass = p.getString("vpw", "").c_str();
    c.tz = p.getString("tz", "").c_str();
    c.openaiKey = p.getString("oai", "").c_str();
    p.end();
    return c;
}

bool configSave(const Config& c) {
    Preferences p;
    if (!p.begin(kNs, false)) return false;
    for (int i = 0; i < kMaxNets; i++) {
        String ks = "s" + String(i), kp = "p" + String(i);
        if (i < (int)c.nets.size()) {
            p.putString(ks.c_str(), c.nets[i].ssid.c_str());
            p.putString(kp.c_str(), c.nets[i].pass.c_str());
        } else {
            p.remove(ks.c_str());
            p.remove(kp.c_str());
        }
    }
    p.putString("url", c.url.c_str());
    p.putString("tok", c.token.c_str());
    p.putString("vpw", c.viewerPass.c_str());
    p.putString("tz", c.tz.c_str());
    p.putString("oai", c.openaiKey.c_str());
    p.end();
    return true;
}

bool configComplete() {
    Config c = configLoad();
    Url u;
    return !c.nets.empty() && (!c.openaiKey.empty() || (!c.token.empty() && parseUrl(c.url, u)));
}
