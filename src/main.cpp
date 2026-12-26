// AliceAI: tap REC, talk, the idea is on the SD card. See docs/superpowers/specs/2026-12-02-aliceai-design.md
#include <Arduino.h>
#include <algorithm>
#include <WiFi.h>
#include <ctime>
#include "core/battery.h"
#include "core/fmt_fr.h"
#include "core/http_util.h"
#include "core/sleep_info.h"
#include "core/sync_policy.h"
#include "core/sync_report.h"
#include "core/tags.h"
#include "core/ui_state.h"
#include "hal/agenda_store.h"
#include "hal/audio_rec.h"
#include "hal/button.h"
#include "hal/clock.h"
#include "hal/config.h"
#include "hal/display.h"
#include "hal/notes_store.h"
#include "hal/pins.h"
#include "hal/power.h"
#include "hal/sdcard.h"
#include "hal/tags_store.h"
#include "hal/touch.h"
#include "net/portal.h"
#include "net/sync_client.h"
#include "net/viewer.h"
#include "net/wifi_mgr.h"
#include "ui/screens.h"

static std::string kTz = "CET-1CEST,M3.5.0,M10.5.0/3";  // default timezone, overridden by the portal setting (Task 10)

static Screen screen = Screen::Home;
static std::vector<NoteMeta> notes;   // newest first
static size_t ideaSel = 0, summaryPage = 0;   // the idea highlighted or open, and the page of its summary
static uint32_t lastEventMs = 0;
static bool wasDown = false;
static uint32_t lastActivityMs = 0, wokeAtMs = 0;
static bool syncAtWake = false;   // pending notes to send once the user has had a quiet moment after waking

static void refreshNotes() {
    notes = notesScan();
    std::sort(notes.begin(), notes.end(), [](const NoteMeta& a, const NoteMeta& b) {
        return a.recordedAt != b.recordedAt ? a.recordedAt > b.recordedAt : a.id > b.id;
    });
}

static HomeData homeData() {
    HomeData d;
    time_t now = time(nullptr);
    d.date = now > 1700000000 ? dateFr(now, kTz.c_str()) : "-- ---";
    d.battery = batteryPercent(batteryMillivolts());
    d.ideas = (uint16_t)notes.size();
    d.pending = 0;
    for (const auto& n : notes) if (n.status == Status::Pending) d.pending++;
    return d;
}

// The side buttons are latched by interrupt on the idea screens only (never while asleep: BOOT wakes the board).
static void listenButtons(bool on) {
    static bool listening = false;
    if (on == listening) return;
    listening = on;
    if (on) buttonStart(); else buttonStop();
}

static void show(Screen s) {
    screen = s;
    listenButtons(s == Screen::Ideas || s == Screen::Idea);
    switch (s) {
        case Screen::Home: drawHome(homeData()); break;
        case Screen::Menu: drawMenu(homeData().pending); break;
        case Screen::Ideas: drawIdeas(notes, ideaSel); break;
        case Screen::Idea: drawIdea(notes[ideaSel], ideaSel, notes.size(), summaryPage, false); break;
        case Screen::Connection:
        case Screen::Settings: break;   // drawn by openViewer() and portalRun()
        case Screen::Error: drawNotice("Erreur", "Carte SD absente", "ou pleine."); break;
        case Screen::Recording: drawRecording(); break;
    }
}

// A touch that starts after the sync has begun abandons it: recording comes first. The tap that ended a
// recording is still down when the sync starts, so only a touch seen after a release counts.
static bool sawRelease = false;
static bool touchAbort() {
    bool down = touchRead().down;
    if (!down) sawRelease = true;
    return sawRelease && down;
}

// Wi-Fi is up only for the time of a sync. Skipped when there is nothing to send and the clock is fine.
// Returns what stopped it (None when all went well or when there was nothing to send); `detail` goes with
// describeProblem(). A problem is only reported when ideas were waiting or the user asked (`asked`): a failed
// clock-only sync stays silent. `asked` also refreshes the agenda when there is no idea to send.
static SyncProblem syncNow(std::string& detail, bool asked = false) {
    detail.clear();
    uint16_t pending = 0;
    for (const auto& n : notes) if (n.status == Status::Pending) pending++;
    const bool report = pending || asked;
    if (batteryLow()) return report ? SyncProblem::LowBattery : SyncProblem::None;   // no Wi-Fi, capture still works
    if (!configComplete()) return report ? SyncProblem::ConfigIncomplete : SyncProblem::None;
    if (!report && clockNow() != 0) return SyncProblem::None;
    sawRelease = false;
    if (report) drawNotice("Envoi", "Synchronisation...", "");
    SyncProblem problem = SyncProblem::None;
    if (wifiConnectKnown(10000)) {
        clockSyncNtp();
        if (pending) {
            SyncKind first = SyncKind::Ok;
            syncAllPending(&first);
            problem = problemFromSync(first);
            if (problem == SyncProblem::None) agendaSyncNow();   // same Wi-Fi session; best effort, an agenda failure is never shown
            Url u;
            Config cfg = configLoad();
            bool direct = !cfg.openaiKey.empty();
            if (problem == SyncProblem::ServerUnreachable && direct) detail = "api.openai.com";
            else if (problem == SyncProblem::ServerUnreachable && parseUrl(cfg.url, u)) detail = serverLabel(u.host, u.port, u.https);
            if (problem == SyncProblem::AuthFailed && direct) detail = "openai";
            if (problem == SyncProblem::ServerError) detail = httpStatusDetail(syncLastHttpStatus());
        } else if (asked) {
            agendaSyncNow();
        }
    } else if (report) {
        problem = problemFromWifi(wifiLastResult());
    }
    wifiOff();
    refreshNotes();
    return problem;
}

static void showProblem(const char* title, SyncProblem p, const std::string& detail) {
    std::string l1, l2;
    describeProblem(p, detail, l1, l2);
    screen = Screen::Error;   // any tap goes back to Home
    drawNotice(title, l1.c_str(), l2.c_str());
}

// Sync, then Home, or the reason nothing was sent (the idea is safe on the SD card either way).
static void syncAndShow(bool asked = false) {
    std::string detail;
    SyncProblem p = syncNow(detail, asked);
    if (p == SyncProblem::None) show(Screen::Home); else showProblem("Envoi impossible", p, detail);
}

static void runPortal() {
    if (batteryLow()) { drawNotice("Batterie faible", "Branche le chargeur", "avant la config."); delay(2500); return; }
    portalRun();  // restarts the board itself when the form is saved; returns on tap or timeout
    refreshNotes();
}

static void openViewer() {
    if (batteryLow()) { screen = Screen::Error; drawNotice("Batterie faible", "Wi-Fi coupé sous 15 %", "Branche le chargeur."); return; }
    drawNotice("Viewer web", "Connexion Wi-Fi...", "");
    if (!wifiConnectKnown(10000)) { showProblem("Viewer web", problemFromWifi(wifiLastResult()), ""); return; }
    if (!viewerStart()) {
        wifiOff();
        screen = Screen::Error;
        drawNotice("Viewer web", "Mot de passe manquant", "(menu Réglages)");
        return;
    }
    screen = Screen::Connection;
    drawNotice("Viewer web", WiFi.localIP().toString().c_str(), WiFi.SSID().c_str());
}

static void closeViewer() {
    viewerStop();
    wifiOff();
    refreshNotes();  // notes may have been deleted from the browser
}

static void startRecording() {
    drawRecording();  // one refresh, then the panel stays still while the microphone runs
    std::string id;
    if (recStart(clockNow(), id)) {
        screen = Screen::Recording;
    } else {
        screen = Screen::Error;
        drawNotice("Erreur", "Enregistrement impossible", recLastError());
    }
}

// After a recording: the upper side button moves up the tag list, the lower one down, a tap checks a tag or, on the last row, validates.
// Blocks until validated. A minute without input validates what is checked so far: nothing is lost either way.
static void pickTags(NoteMeta& m) {
    std::vector<std::string> list = tagsLoad();
    if (list.empty()) return;   // no tags configured yet: straight back, no extra step
    TagPicker picker(list);
    drawTagPicker(picker);
    buttonStart();
    bool released = !touchRead().down;   // the tap that stopped the recording is probably still down
    uint32_t lastInputMs = millis();
    while (millis() - lastInputMs < 60 * 1000) {
        bool redraw = false, done = false;
        if (buttonPressed(Button::Boot)) { picker.prev(); redraw = true; }    // upper button: up
        if (buttonPressed(Button::Power)) { picker.next(); redraw = true; }   // lower button: down
        TouchPoint p = touchRead();
        if (!p.down) released = true;
        else if (released) { released = false; done = picker.press(); redraw = !done; }   // one action per touch
        if (done) break;
        if (redraw) { drawTagPicker(picker); lastInputMs = millis(); }
        delay(20);
    }
    buttonStop();
    m.tags = picker.selected();
    noteWriteMeta(m);
}

static void stopRecording() {
    NoteMeta m;
    if (recStop(m)) pickTags(m);
    refreshNotes();
    syncAndShow();
}

// Both side buttons held 2 s: Alice picture, then light sleep until both are pressed quickly together.
static const uint32_t kSleepHoldMs = 2000;
static uint32_t bothSince = 0;
static void sleepByButtons() {
    listenButtons(false);
    drawSplash(true);                 // the panel keeps the picture with no power
    sleepUntilBothButtons();
    wasDown = false;
    refreshNotes();
    show(Screen::Home);
    lastActivityMs = millis();
}

// The next appointment and open tasks, or the Alice picture when there is nothing to show.
static void drawSleepScreen() {
    char today[11] = "", hhmm[6] = "";
    time_t now = clockNow();
    if (now) {
        struct tm tm;
        localtime_r(&now, &tm);
        strftime(today, sizeof today, "%Y-%m-%d", &tm);
        strftime(hhmm, sizeof hhmm, "%H:%M", &tm);
    }
    SleepInfo info = sleepInfo(notes, agendaItemsFromStore(agendaLoad()), today, hhmm);
    if (info.empty()) drawSplash(true);
    else drawSleepInfo(info, homeData().date, today);
}

// Idle sleep. The board wakes by itself to retry pending ideas (with a growing delay) and to keep the sleep
// screen current; only a touch or BOOT returns. ponytail: redraws at every timer wake, compare before drawing if it flickers too much.
static void sleepIdle() {
    listenButtons(false);
    int failures = 0;
    for (;;) {
        drawSleepScreen();
        bool pending = homeData().pending > 0;
        if (sleepUntilWake((pending ? retryDelayMin(failures) : 60) * 60)) return;
        refreshNotes();
        if (!homeData().pending) continue;
        std::string detail;
        syncNow(detail);
        if (digitalRead(PIN_TP_INT) == LOW || buttonDown(Button::Boot)) return;   // the user came back during the retry
        failures = homeData().pending ? failures + 1 : 0;
    }
}

// Any new touch or side button stops the playback.
static bool stopPlayback() {
    bool up = buttonPressed(Button::Boot), down = buttonPressed(Button::Power);
    return touchAbort() || up || down;
}

static void playIdea() {
    drawIdea(notes[ideaSel], ideaSel, notes.size(), summaryPage, true);
    sawRelease = false;
    bool ok = recPlay(notes[ideaSel].id, stopPlayback);
    wasDown = true;                     // the touch that stopped it does nothing else
    lastActivityMs = millis();
    if (ok) { show(Screen::Idea); return; }
    listenButtons(false);
    screen = Screen::Error;
    drawNotice("Erreur", "Lecture impossible", recLastError());
}

static void handle(Event ev) {
    if (ev == Event::None) return;
    if (ev == Event::SdError) {
        if (recActive()) { NoteMeta m; recStop(m); }
        show(Screen::Error);
        return;
    }
    if (ev == Event::TapPlay && screen == Screen::Idea) { playIdea(); return; }
    if (ev == Event::TapMore && screen == Screen::Idea) { summaryPage++; show(Screen::Idea); return; }
    if (screen == Screen::Menu && ev == Event::TapItem0) { syncAndShow(true); return; }
    Screen next = nextScreen(screen, ev);
    if (screen == Screen::Ideas && next == Screen::Idea) {
        size_t i = ideaSel - ideaSel % kIdeasPerPage + ((int)ev - (int)Event::TapItem0);
        if (i >= notes.size()) return;   // tap on an empty row
        ideaSel = i;
        summaryPage = 0;
    }
    if (screen == Screen::Recording && next == Screen::Home) { stopRecording(); return; }
    if (next == Screen::Recording && screen != Screen::Recording) { startRecording(); return; }
    if (screen == Screen::Connection && next == Screen::Home) { closeViewer(); show(Screen::Home); return; }
    if (next == Screen::Connection) { openViewer(); return; }
    if (next == Screen::Settings) { runPortal(); show(Screen::Home); return; }
    if (next == Screen::Ideas && screen == Screen::Menu) { refreshNotes(); ideaSel = 0; }
    if (next != screen) show(next);
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TP_INT, INPUT);
    buttonInit();
    pinMode(PIN_VBAT_PWR, OUTPUT);
    digitalWrite(PIN_VBAT_PWR, HIGH);  // stay powered when running from the battery
    displayInit();
    screensInit();
    drawIntro();
    drawSplash(true);
    recChime();    // 2 s, which is also how long the picture stays up
    touchInit();
    syncSetAbortCheck(touchAbort);
    Config cfg = configLoad();
    if (!cfg.tz.empty()) kTz = cfg.tz;
    clockInit(kTz.c_str());
    if (sdMount()) {
        recRepairOrphans();
        refreshNotes();
        if (!configComplete()) runPortal();   // first boot: press BOOT to skip, capture works without it
        syncAndShow();
    } else {
        show(Screen::Error);
    }
    lastActivityMs = millis();   // the idle countdown starts once the first screen is up
}

void loop() {
    Event ev = Event::None;
    if (screen == Screen::Recording) ev = recPump();

    TouchPoint p = touchRead();
    if (p.down && !wasDown && millis() - lastEventMs > 250) {
        Event tap = hitTest(screen, p.x, p.y);
        if (tap != Event::None) { ev = tap; lastEventMs = millis(); }
    }
    if (p.down) lastActivityMs = millis();
    wasDown = p.down;

    if (screen == Screen::Connection) {
        viewerLoop();
        if (!viewerRunning()) { closeViewer(); show(Screen::Home); }  // 10 min without a request
    }

    if (ev != Event::None) lastActivityMs = millis();
    handle(ev);

    // Upper side button: previous idea. Lower: next one. Both at once is the sleep gesture, not a move.
    if ((screen == Screen::Ideas || screen == Screen::Idea) && !notes.empty()) {
        bool up = buttonPressed(Button::Boot), down = buttonPressed(Button::Power);
        if (up != down) {
            ideaSel = (ideaSel + (up ? notes.size() - 1 : 1)) % notes.size();
            summaryPage = 0;
            lastActivityMs = millis();
            show(screen);
        }
    }

    bool quiet = screen != Screen::Recording && screen != Screen::Connection;
    if (quiet && buttonDown(Button::Boot) && buttonDown(Button::Power)) {
        if (!bothSince) bothSince = millis();
        else if (millis() - bothSince >= kSleepHoldMs) { bothSince = 0; sleepByButtons(); return; }
    } else {
        bothSince = 0;
    }
    if (quiet && millis() - lastActivityMs > idleTimeoutMs()) {
        sleepIdle();                           // the panel keeps its image with no power
        wasDown = true;                        // the touch that woke the board only wakes it: Home is not on screen yet
        show(Screen::Home);
        lastActivityMs = wokeAtMs = millis();
        syncAtWake = false;
        for (const auto& n : notes) if (n.status == Status::Pending) syncAtWake = true;
    }
    if (syncAtWake && screen == Screen::Home && !p.down && millis() - wokeAtMs > 3000) {
        syncAtWake = false;                    // never delay a tap-to-record: send only after a quiet moment
        syncAndShow();
    }
    delay(screen == Screen::Recording || screen == Screen::Connection ? 2 : 30);
}
