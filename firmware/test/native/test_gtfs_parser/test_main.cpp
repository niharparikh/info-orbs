#include "FeedBuilder.h"
#include "GtfsRealtimeParser.h"
#include <algorithm>
#include <unity.h>

using namespace FeedBuilder;

static const uint32_t NOW = 1700000000;

static GtfsRealtimeParser parser;
static std::string arrivals; // "stop route time;" for each arrival

static bool parse(const std::string &data, int32_t contentLength) {
    size_t pos = 0;
    arrivals = "";
    return parser.parse(
        [&](uint8_t *buffer, size_t size) {
            size = std::min(size, data.size() - pos);
            data.copy(reinterpret_cast<char *>(buffer), size, pos);
            pos += size;
            return size;
        },
        [](const std::string &stopId, const std::string &route, uint32_t time) {
            arrivals += stopId + " " + route + " " + std::to_string(time - NOW) + ";";
        },
        contentLength);
}

static bool parse(const std::string &data) {
    return parse(data, data.size());
}

void setUp() {}
void tearDown() {}

void test_reads_timestamp_and_arrivals() {
    TEST_ASSERT_TRUE(parse(header(NOW) + entity(trip("6") + stop("638N", NOW + 60) + stop("637N", NOW + 120)) + arrival("R20N", "Q", NOW + 180)));
    TEST_ASSERT_EQUAL_UINT32(NOW, parser.getTimestamp());
    TEST_ASSERT_EQUAL_STRING("638N 6 60;637N 6 120;R20N Q 180;", arrivals.c_str());
}

void test_accepts_unknown_content_length() {
    TEST_ASSERT_TRUE(parse(header(NOW) + arrival("638N", "6", NOW + 60), -1));
    TEST_ASSERT_EQUAL_STRING("638N 6 60;", arrivals.c_str());
}

void test_finds_route_after_stops() {
    TEST_ASSERT_TRUE(parse(header(NOW) + entity(stop("638N", NOW + 60) + trip("6"))));
    TEST_ASSERT_EQUAL_STRING("638N 6 60;", arrivals.c_str());
}

void test_ignores_stops_without_arrival_time() {
    // Only a departure (3), or an arrival with just a delay (1)
    std::string departure = bytes(2, bytes(3, number(2, NOW + 60)) + bytes(4, "638N"));
    std::string delay = bytes(2, bytes(2, number(1, 30)) + bytes(4, "638N"));
    TEST_ASSERT_TRUE(parse(header(NOW) + entity(trip("6") + departure + delay)));
    TEST_ASSERT_EQUAL_STRING("", arrivals.c_str());
}

void test_skips_unknown_fields() {
    std::string fixed32 = varint(20 << 3 | 5) + std::string(4, '\xFF');
    std::string fixed64 = varint(21 << 3 | 1) + std::string(8, '\xFF');
    std::string extension = bytes(1001, "nyct"); // The field key has more than one byte
    std::string unknown = fixed32 + fixed64 + number(22, UINT64_MAX) + extension;
    TEST_ASSERT_TRUE(parse(header(NOW) + extension + entity(unknown + trip("6") + unknown + stop("638N", NOW + 60))));
    TEST_ASSERT_EQUAL_STRING("638N 6 60;", arrivals.c_str());
}

void test_skips_oversized_entities() {
    std::string oversized = bytes(2, bytes(1, std::string(20000, 'x')));
    TEST_ASSERT_TRUE(parse(header(NOW) + oversized + arrival("638N", "6", NOW + 60)));
    TEST_ASSERT_EQUAL_INT(1, parser.getSkippedEntities());
    TEST_ASSERT_EQUAL_STRING("638N 6 60;", arrivals.c_str());
}

void test_rejects_every_truncated_feed() {
    std::string feed = header(NOW) + arrival("638N", "6", NOW + 60) + arrival("638S", "6", NOW + 120);
    for (size_t size = 0; size < feed.size(); size++) {
        TEST_ASSERT_FALSE_MESSAGE(parse(feed.substr(0, size), feed.size()), std::to_string(size).c_str());
    }
}

void test_rejects_malformed_feeds() {
    TEST_ASSERT_FALSE_MESSAGE(parse("<html>Service unavailable</html>"), "not a protobuf");
    TEST_ASSERT_FALSE_MESSAGE(parse(header(NOW) + number(2, 1)), "wrong type");
    TEST_ASSERT_FALSE_MESSAGE(parse(header(NOW) + bytes(2, "\x1A\x7F")), "field is longer than its message");
    TEST_ASSERT_FALSE_MESSAGE(parse(header(NOW) + bytes(2, std::string(12, '\xFF'))), "endless varint");
}

void test_rejects_feed_without_timestamp() {
    TEST_ASSERT_FALSE(parse(""));
    TEST_ASSERT_FALSE(parse(arrival("638N", "6", NOW + 60)));
}

void test_can_be_reused() {
    TEST_ASSERT_TRUE(parse(header(NOW)));
    TEST_ASSERT_FALSE(parse(arrival("638N", "6", NOW + 60)));
    TEST_ASSERT_EQUAL_UINT32(0, parser.getTimestamp());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_reads_timestamp_and_arrivals);
    RUN_TEST(test_accepts_unknown_content_length);
    RUN_TEST(test_finds_route_after_stops);
    RUN_TEST(test_ignores_stops_without_arrival_time);
    RUN_TEST(test_skips_unknown_fields);
    RUN_TEST(test_skips_oversized_entities);
    RUN_TEST(test_rejects_every_truncated_feed);
    RUN_TEST(test_rejects_malformed_feeds);
    RUN_TEST(test_rejects_feed_without_timestamp);
    RUN_TEST(test_can_be_reused);
    return UNITY_END();
}
