#include "FeedBuilder.h"
#include "MTALines.h"
#include "MTAWidget.h"
#include <HTTPClient.h>
#include <unity.h>

using namespace FeedBuilder;

static const uint32_t NOW = 1700000000;
static const unsigned long INTERVAL = MTA_UPDATE_INTERVAL * 1000UL;
static const std::string FEED_URL = "https://api-endpoint.mta.info/Dataservice/mtagtfsfeeds/nyct%2Fgtfs";

static ScreenManager screens;

// feed is the last part of the URL, e.g. "-ace" (empty for the numbered lines)
static void setFeed(const std::string &feed, const std::string &entities, uint32_t timestamp = NOW) {
    MockResponse response;
    response.body = header(timestamp) + entities;
    response.size = response.body.size();
    mockServer().responses[FEED_URL + feed] = response;
}

static void setFeedFails(const std::string &feed) {
    mockServer().responses[FEED_URL + feed].code = 503;
}

// Returns the requested feeds since the last call, e.g. "gtfs-ace;"
static std::string takeRequests() {
    std::string result;
    for (const std::string &url : mockServer().requests) {
        result += url.substr(url.find("%2F") + 3) + ";";
    }
    mockServer().requests.clear();
    return result;
}

// Redraws everything and returns the texts of a screen
static std::string drawScreen(MTAWidget &widget, int screen) {
    screens.clearRecords();
    widget.draw(true);
    return screens.textsOn(screen);
}

static uint32_t headerColor(int screen) {
    for (const ScreenManager::Shape &rect : screens.rects) {
        if (rect.screen == screen && rect.y == 0) {
            return rect.color;
        }
    }
    return UINT32_MAX;
}

static const ScreenManager::Text &findText(const std::string &text) {
    static const ScreenManager::Text missing = {-1, "", 0, 0, 0, UINT32_MAX, UINT32_MAX};
    for (const ScreenManager::Text &drawn : screens.texts) {
        if (drawn.text == text) {
            return drawn;
        }
    }
    TEST_FAIL_MESSAGE(("Text not drawn: " + text).c_str());
    return missing;
}

void setUp() {
    mockMillis() = 1000;
    mockServer() = MockServer();
    screens.clearRecords();
}

void tearDown() {}

// *** Configuration ***

void test_each_line_uses_the_correct_feed() {
    const char *const lines[][2] = {
        {"1234567S", "gtfs;"}, {"ACE", "gtfs-ace;"}, {"BDFM", "gtfs-bdfm;"}, {"G", "gtfs-g;"}, {"JZ", "gtfs-jz;"}, {"NQRW", "gtfs-nqrw;"}, {"L", "gtfs-l;"}, {"SIR", "gtfs-si;"}, // groups
        {"6", "gtfs;"},
        {"S", "gtfs;"},
        {"E", "gtfs-ace;"},
        {"M", "gtfs-bdfm;"},
        {"Z", "gtfs-jz;"},
        {"R", "gtfs-nqrw;"}, // single lines
        {"nqrw", "gtfs-nqrw;"}, // lower case
    };
    for (const auto &line : lines) {
        MTAWidget widget(screens, String("X:") + line[0]);
        widget.update();
        TEST_ASSERT_EQUAL_STRING_MESSAGE(line[1], takeRequests().c_str(), line[0]);
    }
}

void test_unknown_or_missing_line_shows_message() {
    MTAWidget widget(screens, "638N:Spring St Uptown,638S,A32S::W 4 St");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("", takeRequests().c_str());
    TEST_ASSERT_EQUAL_STRING("638N|Check line", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("638S|Check line", screens.textsOn(1).c_str());
    TEST_ASSERT_EQUAL_STRING("W 4 St|Check line", screens.textsOn(2).c_str());
    TEST_ASSERT_EQUAL_HEX32(TFT_RED, findText("Check line").color);
}

void test_config_allows_spaces_and_empty_entries() {
    setFeed("", arrival("638N", "6", NOW + 60) + arrival("638S", "6", NOW + 120));
    MTAWidget widget(screens, " 638N : 6 : Spring St : 0x001F ,, 638S:6,");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Spring St|6|1 min", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_HEX32(0x001F, headerColor(0));
    TEST_ASSERT_EQUAL_STRING("638S|6|2 min", screens.textsOn(1).c_str());
    TEST_ASSERT_EQUAL_STRING("", screens.textsOn(2).c_str());
}

void test_ignores_more_than_five_stations() {
    MTAWidget widget(screens, "1:1,2:1,3:1,4:1,5:1,6:G");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs;", takeRequests().c_str());
    TEST_ASSERT_EQUAL_STRING("5|Feed error", drawScreen(widget, 4).c_str());
    TEST_ASSERT_EQUAL_STRING("", screens.textsOn(5).c_str());
}

void test_works_without_stations() {
    MTAWidget widget(screens, "");
    widget.setup();
    widget.update(true);
    widget.draw(true);
    TEST_ASSERT_EQUAL_STRING("", takeRequests().c_str());
    TEST_ASSERT_TRUE(screens.texts.empty());
}

void test_header_color_per_station() {
    MTAWidget widget(screens, "1:1:A:0x4488,2:1:B:DA27,3:1:C,4:1:D:blue,5:1:E:0xFF00FF");
    widget.draw(true);
    TEST_ASSERT_EQUAL_HEX32(0x4488, headerColor(0));
    TEST_ASSERT_EQUAL_HEX32(0x4488, findText("A").background);
    TEST_ASSERT_EQUAL_HEX32(0xDA27, headerColor(1));
    TEST_ASSERT_EQUAL_HEX32_MESSAGE(MTA_HEADER_COLOR, headerColor(2), "missing");
    TEST_ASSERT_EQUAL_HEX32_MESSAGE(MTA_HEADER_COLOR, headerColor(3), "not a number");
    TEST_ASSERT_EQUAL_HEX32_MESSAGE(MTA_HEADER_COLOR, headerColor(4), "too large");
}

// *** Updates ***

void test_shows_arrivals_of_each_station() {
    setFeed("", arrival("638S", "6", NOW + 300) + arrival("638N", "6", NOW + 120) + arrival("638N", "4", NOW + 60) + arrival("999N", "5", NOW + 60));
    setFeed("-nqrw", arrival("R20N", "Q", NOW + 600));
    MTAWidget widget(screens, "638N:6:Uptown,638S:6:Downtown,R20N:R:Union Sq");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Uptown|4|1 min|6|2 min", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("Downtown|6|5 min", screens.textsOn(1).c_str());
    TEST_ASSERT_EQUAL_STRING("Union Sq|Q|10 min", screens.textsOn(2).c_str());
}

void test_same_stop_only_shows_trains_of_its_feed() {
    setFeed("-ace", arrival("A32S", "A", NOW + 60));
    setFeed("-bdfm", arrival("A32S", "F", NOW + 120));
    MTAWidget widget(screens, "A32S:ACE:W 4 St,A32S:BDFM:W 4 St");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("W 4 St|A|1 min", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("W 4 St|F|2 min", screens.textsOn(1).c_str());
}

void test_departed_trains_dont_hide_later_ones() {
    std::string feed;
    for (int i = 1; i <= MTA_MAX_ARRIVALS; i++) {
        feed += arrival("638N", "4", NOW - i);
    }
    setFeed("", feed + arrival("638N", "6", NOW + 60));
    MTAWidget widget(screens, "638N:6:Spring St");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Spring St|6|1 min", drawScreen(widget, 0).c_str());
}

void test_loads_all_feeds_first_and_then_one_per_update() {
    MTAWidget widget(screens, "638N:6,638S:6,A32S:A,R20N:R");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs;gtfs-ace;gtfs-nqrw;", takeRequests().c_str());

    mockMillis() += INTERVAL - 1;
    widget.update();
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", takeRequests().c_str(), "before the interval");

    mockMillis() += 1;
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs;", takeRequests().c_str());
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs-ace;", takeRequests().c_str());
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs-nqrw;", takeRequests().c_str());
    widget.update();
    TEST_ASSERT_EQUAL_STRING("", takeRequests().c_str());
}

void test_most_overdue_feed_is_loaded_first() {
    MTAWidget widget(screens, "638N:6,A32S:A");
    widget.update();
    mockMillis() += INTERVAL;
    widget.update(); // numbered lines, ACE is still waiting
    takeRequests();

    mockMillis() += INTERVAL;
    widget.update();
    TEST_ASSERT_EQUAL_STRING("gtfs-ace;", takeRequests().c_str());
}

void test_middle_button_reloads() {
    MTAWidget widget(screens, "638N:6");
    widget.update();
    takeRequests();

    widget.buttonPressed(BUTTON_LEFT, BTN_SHORT);
    widget.buttonPressed(BUTTON_OK, BTN_LONG);
    TEST_ASSERT_EQUAL_STRING("", takeRequests().c_str());
    widget.buttonPressed(BUTTON_OK, BTN_SHORT);
    TEST_ASSERT_EQUAL_STRING("gtfs;", takeRequests().c_str());
}

// *** Errors ***

void test_failed_feed_only_affects_its_stations() {
    setFeed("", arrival("638N", "6", NOW + 600) + arrival("638S", "6", NOW + 660));
    setFeed("-ace", arrival("A32S", "A", NOW + 720));
    MTAWidget widget(screens, "638N:6:Uptown,638S:6:Downtown,A32S:A:W 4 St");
    widget.update();

    setFeedFails("");
    mockMillis() += INTERVAL;
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Uptown|Feed error", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("Downtown|Feed error", screens.textsOn(1).c_str());
    TEST_ASSERT_EQUAL_STRING("W 4 St|A|11 min", screens.textsOn(2).c_str());
    TEST_ASSERT_EQUAL_HEX32(TFT_RED, findText("Feed error").color);
}

void test_recovers_after_failure() {
    MTAWidget widget(screens, "638N:6:Spring St");
    widget.update(); // no response defined yet
    TEST_ASSERT_EQUAL_STRING("Spring St|Feed error", drawScreen(widget, 0).c_str());

    setFeed("", arrival("638N", "6", NOW + 60));
    mockMillis() += INTERVAL;
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Spring St|6|1 min", drawScreen(widget, 0).c_str());
}

void test_incomplete_download_is_an_error() {
    setFeed("", arrival("638N", "6", NOW + 60) + arrival("638N", "6", NOW + 120));
    std::string &body = mockServer().responses[FEED_URL].body;
    body.resize(body.size() - 5);
    MTAWidget widget(screens, "638N:6:Spring St");
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Spring St|Feed error", drawScreen(widget, 0).c_str());
}

void test_stalled_download_times_out() {
    setFeed("", arrival("638N", "6", NOW + 60));
    mockServer().responses[FEED_URL].size += 100;
    mockServer().responses[FEED_URL].stalls = true;
    MTAWidget widget(screens, "638N:6:Spring St");
    unsigned long start = millis();
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Spring St|Feed error", drawScreen(widget, 0).c_str());
    TEST_ASSERT_LESS_OR_EQUAL(20000, millis() - start);
}

// *** Display ***

void test_messages_without_arrivals() {
    setFeed("", arrival("638N", "6", NOW + 3600));
    MTAWidget widget(screens, "638N:6:Uptown,638S:6:Downtown");
    TEST_ASSERT_EQUAL_STRING("Uptown|No data", drawScreen(widget, 0).c_str());
    widget.update();
    TEST_ASSERT_EQUAL_STRING("Uptown|6|60 min", drawScreen(widget, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("Downtown|No ETA", screens.textsOn(1).c_str());

    mockMillis() += 10 * 60 * 1000;
    TEST_ASSERT_EQUAL_STRING_MESSAGE("Uptown|No data", drawScreen(widget, 0).c_str(), "outdated");
}

void test_counts_down_and_only_redraws_changes() {
    setFeed("", arrival("638N", "6", NOW + 119) + arrival("638S", "6", NOW + 170));
    MTAWidget widget(screens, "638N:6:Uptown,638S:6:Downtown");
    widget.update();
    widget.draw();
    TEST_ASSERT_EQUAL_STRING("Uptown|6|1 min", screens.textsOn(0).c_str());

    screens.clearRecords();
    mockMillis() += 59000;
    widget.draw();
    TEST_ASSERT_TRUE_MESSAGE(screens.texts.size() == 2 && screens.textsOn(1) == "6|1 min", "only the second station changed, without its header");

    screens.clearRecords();
    mockMillis() += 1000;
    widget.draw();
    TEST_ASSERT_EQUAL_STRING("6|Now", screens.textsOn(0).c_str());
    TEST_ASSERT_EQUAL_STRING("", screens.textsOn(1).c_str());

    screens.clearRecords();
    widget.draw();
    TEST_ASSERT_TRUE_MESSAGE(screens.texts.empty() && screens.rects.empty(), "nothing changed");
}

void test_header_is_split_into_two_lines() {
    MTAWidget widget(screens, "1:1:Court Sq,2:1:5 Av Uptown,3:1:Times Sq-42 St downtown,4:1:Broadway Junction,5:1:Marcy-Metropolitan");
    widget.draw(true);
    TEST_ASSERT_EQUAL_STRING("Court Sq|No data", screens.textsOn(0).c_str());
    TEST_ASSERT_EQUAL_STRING("5 Av|Uptown|No data", screens.textsOn(1).c_str());
    TEST_ASSERT_EQUAL_STRING("Times Sq-42 St|downtown|No data", screens.textsOn(2).c_str());
    TEST_ASSERT_EQUAL_STRING("Broadway|Junction|No data", screens.textsOn(3).c_str());
    TEST_ASSERT_EQUAL_STRING_MESSAGE("Marcy-Metropolitan|No data", screens.textsOn(4).c_str(), "no space to split at");
}

void test_line_colors_and_labels() {
    // route in the feed, label, circle, text
    const struct {
        const char *route;
        const char *label;
        uint16_t color;
        uint16_t textColor;
    } lines[] = {
        {"1", "1", MTA_RGB565(0xDB473A), 0xFFFF},
        {"6X", "6X", MTA_RGB565(0x409147), 0xFFFF},
        {"7", "7", MTA_RGB565(0xAB3EA8), 0xFFFF},
        {"Q", "Q", MTA_RGB565(0xF4CE47), 0x0000}, // black text on yellow
        {"GS", "S", MTA_RGB565(0x808183), 0xFFFF},
        {"H", "SR", MTA_RGB565(0x808183), 0xFFFF},
        {"FS", "SF", MTA_RGB565(0x808183), 0xFFFF},
        {"SI", "SIR", MTA_RGB565(0x3376C0), 0xFFFF},
        {"NEW", "NEW", MTA_RGB565(0x808183), 0xFFFF}, // unknown route
    };
    for (const auto &line : lines) {
        setFeed("", arrival("X", line.route, NOW + 60));
        MTAWidget widget(screens, "X:1:Name");
        widget.update();
        TEST_ASSERT_EQUAL_STRING((std::string("Name|") + line.label + "|1 min").c_str(), drawScreen(widget, 0).c_str());
        TEST_ASSERT_EQUAL_INT(1, screens.circles.size());
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(line.color, screens.circles[0].color, line.route);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(line.color, findText(line.label).background, line.route);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(line.textColor, findText(line.label).color, line.route);
    }
    TEST_ASSERT_EQUAL_HEX16(0xF800, MTA_RGB565(0xFF0000));
    TEST_ASSERT_EQUAL_HEX16(0x07E0, MTA_RGB565(0x00FF00));
    TEST_ASSERT_EQUAL_HEX16(0x001F, MTA_RGB565(0x0000FF));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_each_line_uses_the_correct_feed);
    RUN_TEST(test_unknown_or_missing_line_shows_message);
    RUN_TEST(test_config_allows_spaces_and_empty_entries);
    RUN_TEST(test_ignores_more_than_five_stations);
    RUN_TEST(test_works_without_stations);
    RUN_TEST(test_header_color_per_station);
    RUN_TEST(test_shows_arrivals_of_each_station);
    RUN_TEST(test_same_stop_only_shows_trains_of_its_feed);
    RUN_TEST(test_departed_trains_dont_hide_later_ones);
    RUN_TEST(test_loads_all_feeds_first_and_then_one_per_update);
    RUN_TEST(test_most_overdue_feed_is_loaded_first);
    RUN_TEST(test_middle_button_reloads);
    RUN_TEST(test_failed_feed_only_affects_its_stations);
    RUN_TEST(test_recovers_after_failure);
    RUN_TEST(test_incomplete_download_is_an_error);
    RUN_TEST(test_stalled_download_times_out);
    RUN_TEST(test_messages_without_arrivals);
    RUN_TEST(test_counts_down_and_only_redraws_changes);
    RUN_TEST(test_header_is_split_into_two_lines);
    RUN_TEST(test_line_colors_and_labels);
    return UNITY_END();
}
