#include "net/portal.h"
#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include "core/http_util.h"
#include "core/openai.h"
#include "hal/config.h"
#include "hal/pins.h"
#include "ui/screens.h"

static String esc(const std::string& s) {
    String o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}

static std::string val(WebServer& w, const String& name) {
    String v = w.arg(name);
    v.trim();
    return v.c_str();
}

static String page(const Config& c, const char* error) {
    String h = F("<!doctype html><html lang=fr><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
                 "<title>AliceAI</title><style>body{font:16px system-ui;max-width:30rem;margin:1rem auto;padding:0 1rem}"
                 "input{width:100%;box-sizing:border-box;padding:.5rem;margin:.2rem 0 .8rem}button{padding:.7rem 1.2rem;font-size:1rem}"
                 ".e{color:#b00;font-weight:600}small{color:#555}</style><h1>AliceAI</h1>");
    if (error) h += String("<p class=e>") + error + "</p>";
    h += F("<form method=post action=/save><h2>Wi-Fi (5 max)</h2>");
    for (int i = 0; i < kMaxNets; i++) {
        std::string ssid = i < (int)c.nets.size() ? c.nets[i].ssid : "";
        h += "<input name=s" + String(i) + " placeholder='Nom du réseau' value=\"" + esc(ssid) + "\">";
        h += "<input name=p" + String(i) + " type=password autocomplete=new-password placeholder='Mot de passe" +
             String(i < (int)c.nets.size() ? " (vide = inchangé)" : "") + "'>";
    }
    h += F("<h2><label for=oai>Clé OpenAI</label></h2><input id=oai name=oai type=password autocomplete=new-password placeholder='sk-…");
    if (!c.openaiKey.empty()) h += String(" Enregistrée : ") + maskApiKey(c.openaiKey).c_str() + " (vide = inchangée)";
    h += "'>";
    h += F("<small>C'est tout ce qu'il faut : aucun serveur à installer. La clé reste dans l'appareil, "
           "utilise une clé dédiée avec un budget limité.</small>");
    if (!c.openaiKey.empty()) h += F("<p><label><input type=checkbox name=oaidel style='width:auto'> Effacer la clé</label></p>");
    h += c.openaiKey.empty() && !c.url.empty() ? F("<details open>") : F("<details>");
    h += F("<summary>Ou utiliser mon propre serveur</summary><input name=url placeholder='https://…/webhook/aliceai' value=\"");
    h += esc(c.url) + "\"><input name=tok type=password autocomplete=new-password placeholder='Jeton" + String(c.token.empty() ? "" : " (vide = inchangé)") + "'></details>";
    h += F("<h2>Viewer web</h2><input name=vpw type=password autocomplete=new-password placeholder='Mot de passe");
    h += String(c.viewerPass.empty() ? "" : " (vide = inchangé)") + "'>";
    h += "<h2>Fuseau</h2><input name=tz placeholder='CET-1CEST,M3.5.0,M10.5.0/3' value=\"";
    h += esc(c.tz);
    h += "\"><small>Vide = Paris.</small><p><button>Enregistrer</button></p></form>";
    return h;
}

static std::string newPassword() {
    static const char a[] = "abcdefghjkmnpqrstuvwxyz23456789";  // no look-alikes
    std::string p;
    for (int i = 0; i < 8; i++) p += a[esp_random() % (sizeof a - 1)];
    return p;
}

bool portalRun() {
    std::string pw = newPassword();
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP("AliceAI-setup", pw.c_str());
    if (!apOk) { drawNotice("Config", "softAP echec", ""); delay(4000); return false; }
    DNSServer dns;
    dns.start(53, "*", WiFi.softAPIP());  // captive portal: the phone opens the form by itself
    WebServer web(80);
    Config current = configLoad();
    bool saved = false;
    String error;

    auto form = [&]() { web.send(200, "text/html; charset=utf-8", page(configLoad(), error.length() ? error.c_str() : nullptr)); };
    web.on("/", HTTP_GET, form);
    web.onNotFound([&]() { web.sendHeader("Location", "http://192.168.4.1/"); web.send(302); });
    web.on("/save", HTTP_POST, [&]() {
        Config old = configLoad(), c;
        for (int i = 0; i < kMaxNets; i++) {
            std::string ssid = val(web, "s" + String(i)), pass = val(web, "p" + String(i));
            if (ssid.empty()) continue;
            // blank password keeps the saved one only for the same network name
            if (pass.empty() && i < (int)old.nets.size() && old.nets[i].ssid == ssid) pass = old.nets[i].pass;
            c.nets.push_back({ssid, pass});
        }
        c.url = val(web, "url");
        c.token = val(web, "tok");
        if (c.token.empty()) c.token = old.token;
        c.viewerPass = val(web, "vpw");
        if (c.viewerPass.empty()) c.viewerPass = old.viewerPass;
        c.tz = val(web, "tz");
        c.openaiKey = val(web, "oai");
        if (web.hasArg("oaidel")) c.openaiKey = "";
        else if (c.openaiKey.empty()) c.openaiKey = old.openaiKey;
        Url u;
        if (c.nets.empty()) error = "Ajoute au moins un réseau Wi-Fi.";
        else if (!c.openaiKey.empty() && !isValidApiKey(c.openaiKey)) error = "Clé OpenAI invalide (elle commence par sk-).";
        else if (c.openaiKey.empty() && c.url.empty()) error = "Colle ta clé OpenAI.";
        else if (c.openaiKey.empty() && !parseUrl(c.url, u)) error = "URL du serveur invalide (http:// ou https://).";
        else if (c.openaiKey.empty() && c.token.empty()) error = "Le jeton est obligatoire avec un serveur.";
        else if (!configSave(c)) error = "Échec d'écriture, réessaie.";
        else error = "";
        if (error.length()) { form(); return; }
        web.send(200, "text/html; charset=utf-8", "<meta charset=utf-8><meta name=viewport content='width=device-width'><h1>Enregistré</h1><p>AliceAI redémarre.</p>");
        saved = true;
    });
    web.begin();

    drawNotice("Config", "Wi-Fi AliceAI-setup", ("mdp " + pw).c_str());
    pinMode(PIN_BOOT, INPUT_PULLUP);
    uint32_t t0 = millis();
    const char* why = "delai depasse";
    while (!saved && millis() - t0 < 10 * 60 * 1000) {
        dns.processNextRequest();
        web.handleClient();
        if (millis() - t0 > 1500 && digitalRead(PIN_BOOT) == LOW) { why = "bouton BOOT"; break; }
        delay(5);
    }
    if (saved) { delay(800); web.stop(); ESP.restart(); }
    web.stop();
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    drawNotice("Config fermee", why, "");  // shown until the next screen: tells why the portal ended
    delay(3000);
    return false;
}
