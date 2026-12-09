#pragma once

enum class Screen { Home, Menu, Recording, Ideas, Connection, Settings, Error };

enum class Event {
    None,
    TapRec, TapMenu, TapItem0, TapItem1, TapItem2, TapItem3,
    Back, SdError, RecordMaxReached, Timeout
};

// Pure transition table. Events that mean nothing on the current screen leave it unchanged.
Screen nextScreen(Screen cur, Event ev);
