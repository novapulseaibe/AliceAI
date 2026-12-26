#include "ui/screens.h"
#include <algorithm>
#include <U8g2_for_Adafruit_GFX.h>
#include "core/wrap.h"
#include "hal/display.h"
#include "ui/intro.h"
#include "ui/splash.h"

static U8G2_FOR_ADAFRUIT_GFX u8;

// Touch targets (200x200 panel). REC is 120x58, above the 60 px minimum on its short side once the 8 px
// finger tolerance below is counted.
static const int REC_X = 40, REC_Y = 132, REC_W = 120, REC_H = 58;
static const int MENU_X = 156, HEADER_H = 34;
static const int ITEM_Y0 = 40, ITEM_H = 38;

static const uint8_t* F_BIG = u8g2_font_helvB18_tf;
static const uint8_t* F_BOLD = u8g2_font_helvB14_tf;
static const uint8_t* F_TEXT = u8g2_font_helvR14_tf;   // note titles and summaries
static const uint8_t* F_REG = u8g2_font_helvR12_tf;
static const int PLAY_Y = 162, PLAY_H = 34;

void screensInit() {
    u8.begin(epd);
    u8.setFontMode(1);  // transparent background
    u8.setForegroundColor(GxEPD_BLACK);
    u8.setBackgroundColor(GxEPD_WHITE);
}

// Partial refresh for state changes, a full refresh every 20 pages against ghosting.
template <class F>
static void page(F body, bool forceFull = false) {
    static int count = 0;
    if (forceFull || count++ % 20 == 0) epd.setFullWindow();
    else epd.setPartialWindow(0, 0, EPD_W, EPD_H);
    epd.firstPage();
    do {
        epd.fillScreen(GxEPD_WHITE);
        u8.setForegroundColor(GxEPD_BLACK);
        body();
    } while (epd.nextPage());
}

static void text(int x, int y, const std::string& s, const uint8_t* font) {
    u8.setFont(font);
    u8.setFontMode(1);   // transparent: setFont() resets it to opaque, whose white glyph boxes erase white text on black (REC)
    u8.setCursor(x, y);
    u8.print(s.c_str());
}

static void textRight(int xRight, int y, const std::string& s, const uint8_t* font) {
    u8.setFont(font);
    text(xRight - u8.getUTF8Width(s.c_str()), y, s, font);
}

static void textCenter(int cx, int y, const std::string& s, const uint8_t* font) {
    u8.setFont(font);
    text(cx - u8.getUTF8Width(s.c_str()) / 2, y, s, font);
}

// Cut at a character boundary (never inside a UTF-8 sequence) so that it fits in maxW pixels.
static std::string fit(std::string s, int maxW, const uint8_t* font) {
    u8.setFont(font);
    while (!s.empty() && u8.getUTF8Width(s.c_str()) > maxW) {
        s.pop_back();
        while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
    }
    return s;
}

static void menuIcon() {
    for (int i = 0; i < 3; i++) epd.fillRect(MENU_X + 16, 10 + i * 7, 22, 3, GxEPD_BLACK);
}

static void batteryIcon(int x, int y, int pct) {
    epd.drawRect(x, y, 24, 12, GxEPD_BLACK);
    epd.fillRect(x + 24, y + 3, 2, 6, GxEPD_BLACK);
    int w = (20 * pct) / 100;
    if (w > 0) epd.fillRect(x + 2, y + 2, w, 8, GxEPD_BLACK);
}

static void header(const char* title) {
    text(6, 24, title, F_BOLD);
    epd.drawFastHLine(0, HEADER_H, EPD_W, GxEPD_BLACK);
}

// Tags as big pills, one per row, centred on the panel. Checked = filled, cursor = extra outer ring.
// "Valider" is a pill of its own at the bottom (filled while it holds the cursor). More tags than fit:
// the window follows the cursor.
void drawTagPicker(const TagPicker& p) {
    const int PH = 30, PITCH = 38, AREA_Y = 40, AREA_H = 118, MAXW = 186, MINW = 100, VIS = 3;
    const size_t n = p.rows() - 1;
    size_t focus = p.onValidateRow() && n ? n - 1 : p.cursor();   // on Valider: the last pills stay in view
    size_t top = focus < (size_t)VIS ? 0 : focus - (VIS - 1);
    size_t shown = std::min<size_t>(VIS, n - std::min(n, top));
    int y0 = AREA_Y + (AREA_H - ((int)shown * PITCH - (PITCH - PH))) / 2;

    page([&] {
        header("Tags");
        textRight(194, 24, std::to_string(p.cursor() + 1) + "/" + std::to_string(p.rows()), F_REG);
        for (size_t k = 0; k < shown; k++) {
            size_t i = top + k;
            std::string label = fit(p.label(i), MAXW - 28, F_BOLD);
            u8.setFont(F_BOLD);
            int w = std::max(MINW, u8.getUTF8Width(label.c_str()) + 28);
            int x = (EPD_W - w) / 2, y = y0 + (int)k * PITCH;
            bool on = i == p.cursor(), chk = p.checked(i);
            if (chk) epd.fillRoundRect(x, y, w, PH, PH / 2, GxEPD_BLACK);
            else epd.drawRoundRect(x, y, w, PH, PH / 2, GxEPD_BLACK);
            if (on) epd.drawRoundRect(x - 4, y - 4, w + 8, PH + 8, PH / 2 + 4, GxEPD_BLACK);
            u8.setForegroundColor(chk ? GxEPD_WHITE : GxEPD_BLACK);
            textCenter(100, y + 21, label, F_BOLD);
        }
        const int vw = 110, vx = (EPD_W - vw) / 2, vy = 164, vh = 28;
        bool on = p.onValidateRow();
        if (on) epd.fillRoundRect(vx, vy, vw, vh, vh / 2, GxEPD_BLACK);
        else epd.drawRoundRect(vx, vy, vw, vh, vh / 2, GxEPD_BLACK);
        u8.setForegroundColor(on ? GxEPD_WHITE : GxEPD_BLACK);
        textCenter(100, vy + 20, "Valider", F_BOLD);
    });
}

// Each step is a partial refresh of the text band only (~0.3 s), uncovering a bit more of the word.
void drawIntro() {
    const int STEPS = 10, x = (EPD_W - INTRO_W) / 2, y = (EPD_H - INTRO_H) / 2;
    page([] {}, true);   // start from a clean white panel
    for (int s = 1; s <= STEPS; s++) {
        int w = INTRO_W * s / STEPS;
        epd.setPartialWindow(0, y, EPD_W, INTRO_H);
        epd.firstPage();
        do {
            epd.fillScreen(GxEPD_WHITE);
            epd.drawBitmap(x, y, INTRO_BITS, INTRO_W, INTRO_H, GxEPD_BLACK);
            epd.fillRect(x + w, y, INTRO_W - w, INTRO_H, GxEPD_WHITE);
        } while (epd.nextPage());
    }
}

void drawSplash(bool full) {
    page([&] { epd.drawBitmap(0, 0, SPLASH_BITS, SPLASH_W, SPLASH_H, GxEPD_BLACK); }, full);
}

void drawHome(const HomeData& d) {
    page([&] {
        text(6, 24, "ALICE", F_BOLD);
        text(68, 24, d.date, F_REG);
        batteryIcon(128, 11, d.battery);
        menuIcon();
        epd.drawFastHLine(0, HEADER_H, EPD_W, GxEPD_BLACK);

        text(6, 62, "AUJOURD'HUI", F_BIG);
        text(6, 92, "IDÉES", F_REG);
        textRight(194, 92, std::to_string(d.ideas), F_BIG);
        text(6, 114, "EN ATTENTE", F_REG);
        textRight(194, 114, std::to_string(d.pending), F_BIG);

        epd.fillRoundRect(REC_X, REC_Y, REC_W, REC_H, 10, GxEPD_BLACK);
        epd.fillCircle(REC_X + 28, REC_Y + REC_H / 2, 9, GxEPD_WHITE);
        u8.setForegroundColor(GxEPD_WHITE);
        text(REC_X + 50, REC_Y + 36, "REC", F_BIG);
    });
}

void drawMenu(size_t pending) {
    std::string send = pending ? "Envoyer (" + std::to_string(pending) + ")" : "Envoyer";
    const char* items[4] = {send.c_str(), "Idées", "Connexion (web)", "Réglages"};
    page([&] {
        header("Menu");
        for (int i = 0; i < 4; i++) {
            int y = ITEM_Y0 + i * ITEM_H;
            text(14, y + 25, items[i], F_BOLD);
            epd.drawFastHLine(8, y + ITEM_H - 2, EPD_W - 16, GxEPD_BLACK);
        }
    });
}

// The fonts stop at Latin-1: swap the few characters the model likes that would otherwise vanish.
static std::string printable(std::string s) {
    static const char* swaps[][2] = {{"\u2019", "'"}, {"\u0153", "oe"}, {"\u2026", "..."}, {"\u2013", "-"}, {"\u2014", "-"}};
    for (auto& w : swaps) {
        size_t at;
        while ((at = s.find(w[0])) != std::string::npos) s.replace(at, std::string(w[0]).size(), w[1]);
    }
    return s;
}

// Kept on the panel while the board sleeps. `date` is the header ("25 DÉC"), `today` "YYYY-MM-DD".
void drawSleepInfo(const SleepInfo& info, const std::string& date, const std::string& today) {
    page([&] {
        header(date.c_str());
        int y = 56;
        if (info.hasEvent) {
            std::string when = info.date == today ? "Aujourd'hui" : info.date.substr(8, 2) + "/" + info.date.substr(5, 2);
            if (!info.time.empty()) when += "  " + info.time;
            text(8, y, when, F_BOLD);
            text(8, y + 22, fit(printable(info.text), EPD_W - 16, F_TEXT), F_TEXT);
            y += 54;
        }
        if (info.openTasks) {
            text(8, y, "À faire (" + std::to_string(info.openTasks) + ")", F_BOLD);
            for (size_t i = 0; i < info.tasks.size(); i++)
                text(8, y + 22 + (int)i * 20, fit("- " + printable(info.tasks[i]), EPD_W - 16, F_REG), F_REG);
        }
    });
}

void drawRecording() {
    page([&] {
        epd.fillCircle(100, 66, 22, GxEPD_BLACK);
        textCenter(100, 124, "ENREGISTREMENT", F_BOLD);
        textCenter(100, 150, "Touche pour arrêter", F_REG);
    });
}

static std::string titleOf(const NoteMeta& n) { return n.title.empty() ? "Idée en attente" : printable(n.title); }

void drawIdeas(const std::vector<NoteMeta>& notes, size_t selected) {
    page([&] {
        header("Idées");
        if (notes.empty()) {
            text(10, 80, "Aucune idée pour", F_TEXT);
            text(10, 102, "le moment.", F_TEXT);
            return;
        }
        textRight(194, 24, std::to_string(selected + 1) + "/" + std::to_string(notes.size()), F_REG);
        size_t top = selected - selected % kIdeasPerPage;
        for (size_t k = 0; k < kIdeasPerPage && top + k < notes.size(); k++) {
            const NoteMeta& n = notes[top + k];
            int y = ITEM_Y0 + (int)k * ITEM_H;
            bool on = top + k == selected;
            if (on) epd.fillRoundRect(2, y, EPD_W - 4, ITEM_H - 3, 6, GxEPD_BLACK);
            u8.setForegroundColor(on ? GxEPD_WHITE : GxEPD_BLACK);
            text(10, y + 24, fit(titleOf(n), 180, F_TEXT), F_TEXT);
            u8.setForegroundColor(GxEPD_BLACK);
        }
    });
}

void drawIdea(const NoteMeta& n, size_t index, size_t total, size_t summaryPage, bool playing) {
    auto wrapIn = [](const std::string& s, const uint8_t* font) {
        u8.setFont(font);
        return wrapText(s, [](const std::string& l) { return u8.getUTF8Width(l.c_str()) <= EPD_W - 16; });
    };
    std::vector<std::string> title = wrapIn(titleOf(n), F_BOLD);
    if (title.size() > 2) {
        title.resize(2);
        title[1] = fit(title[1], EPD_W - 32, F_BOLD) + "..";
    }
    std::string summary = n.status == Status::Pending ? "Pas encore transcrite." : printable(n.summary);
    if (summary.empty()) summary = "Pas de résumé.";
    std::vector<std::string> body = wrapIn(summary, F_TEXT);

    const int LINE = 19, bodyY = 60 + (int)title.size() * 20;
    const size_t perPage = (158 - bodyY) / LINE + 1;
    const size_t pages = std::max<size_t>(1, (body.size() + perPage - 1) / perPage);
    const size_t shown = summaryPage % pages;

    page([&] {
        header(("< " + std::to_string(index + 1) + "/" + std::to_string(total)).c_str());
        if (pages > 1) textRight(194, 24, "suite " + std::to_string(shown + 1) + "/" + std::to_string(pages), F_REG);
        for (size_t i = 0; i < title.size(); i++) text(8, 56 + (int)i * 20, title[i], F_BOLD);
        for (size_t i = 0; i < perPage && shown * perPage + i < body.size(); i++)
            text(8, bodyY + (int)i * LINE, body[shown * perPage + i], F_TEXT);
        epd.fillRoundRect(30, PLAY_Y, 140, PLAY_H, 10, GxEPD_BLACK);
        u8.setForegroundColor(GxEPD_WHITE);
        textCenter(100, PLAY_Y + 24, playing ? "Stop" : "Écouter", F_BOLD);
    });
}

// Biggest of bold 14 / bold 12 / regular 10 in which `s` fits the panel width.
static const uint8_t* noticeFont(const char* s) {
    const uint8_t* fonts[3] = {F_BIG, F_BOLD, F_REG};
    for (const uint8_t* f : fonts) { u8.setFont(f); if (u8.getUTF8Width(s) <= EPD_W - 16) return f; }
    return F_REG;
}

void drawNotice(const char* title, const char* line1, const char* line2) {
    page([&] {
        header(title);
        text(8, 80, line1, noticeFont(line1));
        text(8, 112, line2, noticeFont(line2));
        text(8, 186, "Touche pour revenir", F_REG);
    });
}

Event hitTest(Screen s, int16_t x, int16_t y) {
    auto in = [&](int rx, int ry, int rw, int rh) {
        const int tol = 8;  // fingers are bigger than the targets
        return x >= rx - tol && x < rx + rw + tol && y >= ry - tol && y < ry + rh + tol;
    };
    switch (s) {
        case Screen::Home:
            if (in(REC_X, REC_Y, REC_W, REC_H)) return Event::TapRec;
            if (x >= MENU_X && y < HEADER_H) return Event::TapMenu;
            break;
        case Screen::Menu: {
            if (y < HEADER_H) return Event::Back;
            int i = (y - ITEM_Y0) / ITEM_H;
            if (y >= ITEM_Y0 && i >= 0 && i < 4) return (Event)((int)Event::TapItem0 + i);
            break;
        }
        case Screen::Recording:
            return Event::TapRec;  // the whole panel is the stop button
        case Screen::Error:
            return Event::Back;
        case Screen::Connection:
            return Event::Back;  // any tap stops the viewer
        case Screen::Ideas: {
            if (y < HEADER_H) return Event::Back;
            int i = (y - ITEM_Y0) / ITEM_H;
            if (y >= ITEM_Y0 && i < (int)kIdeasPerPage) return (Event)((int)Event::TapItem0 + i);
            break;
        }
        case Screen::Idea:
            if (y < HEADER_H + 4) return Event::Back;
            return y >= PLAY_Y - 8 ? Event::TapPlay : Event::TapMore;
        case Screen::Settings:
            if (y < HEADER_H + 10) return Event::Back;
            break;
    }
    return Event::None;
}
