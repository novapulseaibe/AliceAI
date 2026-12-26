#include "core/ui_state.h"

Screen nextScreen(Screen cur, Event ev) {
    switch (cur) {
        case Screen::Home:
            if (ev == Event::TapRec) return Screen::Recording;
            if (ev == Event::TapMenu) return Screen::Menu;
            if (ev == Event::SdError) return Screen::Error;
            break;
        case Screen::Menu:
            if (ev == Event::Back) return Screen::Home;
            if (ev == Event::TapItem0) return Screen::Home;   // "Envoyer": main.cpp syncs on the way
            if (ev == Event::TapItem1) return Screen::Ideas;
            if (ev == Event::TapItem2) return Screen::Connection;
            if (ev == Event::TapItem3) return Screen::Settings;
            break;
        case Screen::Recording:
            if (ev == Event::TapRec || ev == Event::RecordMaxReached) return Screen::Home;
            if (ev == Event::SdError) return Screen::Error;
            break;
        case Screen::Ideas:
            if (ev >= Event::TapItem0 && ev <= Event::TapItem3) return Screen::Idea;
            if (ev == Event::Back) return Screen::Home;
            break;
        case Screen::Idea:
            if (ev == Event::Back) return Screen::Ideas;
            break;
        case Screen::Connection:
        case Screen::Settings:
        case Screen::Error:
            if (ev == Event::Back) return Screen::Home;
            break;
    }
    return cur;
}
