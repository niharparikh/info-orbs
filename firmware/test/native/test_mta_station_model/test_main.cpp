#include "MTAStationModel.h"
#include <unity.h>

static const uint32_t NOW = 1700000000;

static MTAStationModel station;

// Returns "route time;" for each displayed row
static std::string rowsAt(uint32_t now) {
    MTAArrivalRow rows[MTA_MAX_ROWS];
    int count = station.getArrivalRows(rows, now);
    std::string result;
    for (int i = 0; i < count; i++) {
        result += std::string(rows[i].route.c_str()) + " " + rows[i].time.c_str() + ";";
    }
    return result;
}

void setUp() {
    station = MTAStationModel();
    station.beginUpdate();
}

void tearDown() {}

void test_has_no_rows_without_arrivals() {
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("", rowsAt(NOW).c_str());
}

void test_sorts_arrivals_and_shows_the_first_three() {
    station.addArrival("4", NOW + 600);
    station.addArrival("6", NOW + 120);
    station.addArrival("5", NOW + 900);
    station.addArrival("6X", NOW + 300);
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("6 2 min;6X 5 min;4 10 min;", rowsAt(NOW).c_str());
}

void test_rounds_minutes_down() {
    station.addArrival("1", NOW);
    station.addArrival("2", NOW + 59);
    station.addArrival("3", NOW + 60);
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("1 Now;2 Now;3 1 min;", rowsAt(NOW).c_str());
}

void test_later_trains_move_up_after_departures() {
    for (int i = 1; i <= 5; i++) {
        station.addArrival(String((unsigned int) i), NOW + i * 60);
    }
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("3 Now;4 1 min;5 2 min;", rowsAt(NOW + 180).c_str());
    TEST_ASSERT_EQUAL_STRING("5 Now;", rowsAt(NOW + 241).c_str());
    TEST_ASSERT_EQUAL_STRING("", rowsAt(NOW + 301).c_str());
}

void test_keeps_the_soonest_arrivals_if_there_are_too_many() {
    // Latest first, so the first ones have to be replaced
    for (int i = MTA_MAX_ARRIVALS + 4; i >= 1; i--) {
        station.addArrival(String((unsigned int) i), NOW + i * 60);
    }
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("1 1 min;2 2 min;3 3 min;", rowsAt(NOW).c_str());
    TEST_ASSERT_EQUAL_STRING("4 Now;5 1 min;6 2 min;", rowsAt(NOW + 240).c_str());
}

void test_update_is_only_visible_after_commit() {
    station.addArrival("6", NOW + 60);
    station.commitUpdate();

    station.beginUpdate();
    station.addArrival("4", NOW + 120);
    TEST_ASSERT_EQUAL_STRING("6 1 min;", rowsAt(NOW).c_str());
    station.commitUpdate();
    TEST_ASSERT_EQUAL_STRING("4 2 min;", rowsAt(NOW).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_has_no_rows_without_arrivals);
    RUN_TEST(test_sorts_arrivals_and_shows_the_first_three);
    RUN_TEST(test_rounds_minutes_down);
    RUN_TEST(test_later_trains_move_up_after_departures);
    RUN_TEST(test_keeps_the_soonest_arrivals_if_there_are_too_many);
    RUN_TEST(test_update_is_only_visible_after_commit);
    return UNITY_END();
}
