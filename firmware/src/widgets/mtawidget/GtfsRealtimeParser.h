#ifndef GTFS_REALTIME_PARSER_H
#define GTFS_REALTIME_PARSER_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// Minimal streaming decoder for GTFS-Realtime trip updates (protobuf).
// Holds only one feed entity in memory at a time and ignores all fields it doesn't need.
// Has no Arduino dependencies, so it can be compiled and tested on a computer.
class GtfsRealtimeParser {
public:
    // Reads up to size bytes, returns the number of bytes read (less than size on end of stream or timeout)
    using ReadCallback = std::function<size_t(uint8_t *buffer, size_t size)>;
    using ArrivalCallback = std::function<void(const std::string &stopId, const std::string &route, uint32_t arrival)>;

    // Returns false if the feed is malformed or incomplete.
    // Use contentLength = -1 if the size of the feed is unknown.
    bool parse(const ReadCallback &read, const ArrivalCallback &onArrival, int32_t contentLength = -1);

    // Creation time of the feed (UTC epoch seconds)
    uint32_t getTimestamp() const;
    // Number of entities that were too large to be processed
    int getSkippedEntities() const;

private:
    static constexpr size_t MAX_ENTITY_SIZE = 8192;

    uint32_t m_timestamp = 0;
    int m_skippedEntities = 0;
};

#endif // GTFS_REALTIME_PARSER_H
