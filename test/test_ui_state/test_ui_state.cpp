#include <unity.h>
#include "core/ui_state.h"

void setUp() {}
void tearDown() {}

#define ASSERT_NEXT(from, ev, to) TEST_ASSERT_TRUE(nextScreen(Screen::from, Event::ev) == Screen::to)

void test_rec_tap_starts_and_stops_recording() {
    ASSERT_NEXT(Home, TapRec, Recording);
    ASSERT_NEXT(Recording, TapRec, Home);
    ASSERT_NEXT(Recording, RecordMaxReached, Home);
}

void test_menu_opens_and_routes_each_item() {
    ASSERT_NEXT(Home, TapMenu, Menu);
    ASSERT_NEXT(Menu, Back, Home);
    ASSERT_NEXT(Menu, TapItem0, Recording);
    ASSERT_NEXT(Menu, TapItem1, Ideas);
    ASSERT_NEXT(Menu, TapItem2, Connection);
    ASSERT_NEXT(Menu, TapItem3, Settings);
}

void test_sd_error_shows_error_screen_from_home_and_recording() {
    ASSERT_NEXT(Home, SdError, Error);
    ASSERT_NEXT(Recording, SdError, Error);
    ASSERT_NEXT(Error, Back, Home);
}

void test_back_returns_home_from_sub_screens() {
    ASSERT_NEXT(Ideas, Back, Home);
    ASSERT_NEXT(Connection, Back, Home);
    ASSERT_NEXT(Settings, Back, Home);
}

void test_ideas_list_opens_one_idea_and_back_returns_to_the_list() {
    ASSERT_NEXT(Ideas, TapItem0, Idea);
    ASSERT_NEXT(Ideas, TapItem3, Idea);
    ASSERT_NEXT(Idea, TapPlay, Idea);
    ASSERT_NEXT(Idea, TapMore, Idea);
    ASSERT_NEXT(Idea, Back, Ideas);
}

void test_meaningless_events_leave_the_screen_unchanged() {
    ASSERT_NEXT(Home, TapItem2, Home);
    ASSERT_NEXT(Home, None, Home);
    ASSERT_NEXT(Recording, TapMenu, Recording);  // can't open the menu mid-recording
    ASSERT_NEXT(Error, TapRec, Error);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_rec_tap_starts_and_stops_recording);
    RUN_TEST(test_menu_opens_and_routes_each_item);
    RUN_TEST(test_sd_error_shows_error_screen_from_home_and_recording);
    RUN_TEST(test_back_returns_home_from_sub_screens);
    RUN_TEST(test_ideas_list_opens_one_idea_and_back_returns_to_the_list);
    RUN_TEST(test_meaningless_events_leave_the_screen_unchanged);
    return UNITY_END();
}
