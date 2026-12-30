#ifndef FEED_BUILDER_H
#define FEED_BUILDER_H

#include <cstdint>
#include <string>

// Creates GTFS-Realtime feeds (protobuf) for the tests
namespace FeedBuilder {

inline std::string varint(uint64_t value) {
    std::string result;
    while (value > 0x7F) {
        result += static_cast<char>((value & 0x7F) | 0x80);
        value >>= 7;
    }
    return result + static_cast<char>(value);
}

inline std::string number(uint32_t field, uint64_t value) {
    return varint(field << 3) + varint(value);
}

inline std::string bytes(uint32_t field, const std::string &value) {
    return varint(field << 3 | 2) + varint(value.size()) + value;
}

inline std::string header(uint32_t timestamp) {
    return bytes(1, bytes(1, "2.0") + number(3, timestamp));
}

inline std::string trip(const std::string &route) {
    return bytes(1, bytes(1, "trip-id") + bytes(5, route));
}

inline std::string stop(const std::string &stopId, uint32_t arrival) {
    return bytes(2, bytes(2, number(2, arrival)) + bytes(4, stopId));
}

// tripUpdate consists of trip() and any number of stop()
inline std::string entity(const std::string &tripUpdate) {
    return bytes(2, bytes(1, "entity-id") + bytes(3, tripUpdate));
}

inline std::string arrival(const std::string &stopId, const std::string &route, uint32_t time) {
    return entity(trip(route) + stop(stopId, time));
}

} // namespace FeedBuilder

#endif // FEED_BUILDER_H
