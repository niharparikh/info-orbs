#include "GtfsRealtimeParser.h"

#include <algorithm>
#include <memory>
#include <new>

namespace {

// Protobuf wire types
constexpr uint8_t WIRE_VARINT = 0;
constexpr uint8_t WIRE_FIXED64 = 1;
constexpr uint8_t WIRE_LENGTH = 2;
constexpr uint8_t WIRE_FIXED32 = 5;

// Field numbers, see https://gtfs.org/documentation/realtime/proto/
constexpr uint32_t FEED_HEADER = 1;
constexpr uint32_t FEED_ENTITY = 2;
constexpr uint32_t HEADER_TIMESTAMP = 3;
constexpr uint32_t ENTITY_TRIP_UPDATE = 3;
constexpr uint32_t TRIP_UPDATE_TRIP = 1;
constexpr uint32_t TRIP_UPDATE_STOP_TIME_UPDATE = 2;
constexpr uint32_t TRIP_ROUTE_ID = 5;
constexpr uint32_t STOP_TIME_ARRIVAL = 2;
constexpr uint32_t STOP_TIME_STOP_ID = 4;
constexpr uint32_t STOP_TIME_EVENT_TIME = 2;

// Iterates over the fields of one in-memory message
class MessageReader {
public:
    MessageReader() = default;
    MessageReader(const uint8_t *data, size_t size) : m_pos(data), m_end(data + size) {}

    // Advances to the next field, returns false at the end of the message or on error
    bool next() {
        if (!m_ok || m_pos == m_end) {
            return false;
        }
        uint64_t key;
        if (!readVarint(key)) {
            return false;
        }
        m_field = key >> 3;
        m_wireType = key & 7;
        switch (m_wireType) {
        case WIRE_VARINT:
            return readVarint(m_value);
        case WIRE_FIXED64:
            return take(8);
        case WIRE_FIXED32:
            return take(4);
        case WIRE_LENGTH: {
            uint64_t size;
            return readVarint(size) && take(size);
        }
        default:
            return fail();
        }
    }

    bool isVarint(uint32_t field) const { return m_field == field && m_wireType == WIRE_VARINT; }
    bool isLength(uint32_t field) const { return m_field == field && m_wireType == WIRE_LENGTH; }
    uint64_t value() const { return m_value; }
    MessageReader message() const { return MessageReader(m_data, m_size); }
    std::string string() const { return std::string(reinterpret_cast<const char *>(m_data), m_size); }
    bool ok() const { return m_ok; }

private:
    bool fail() {
        m_ok = false;
        return false;
    }

    bool readVarint(uint64_t &value) {
        value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (m_pos == m_end) {
                return fail();
            }
            uint8_t byte = *m_pos++;
            value |= static_cast<uint64_t>(byte & 0x7F) << shift;
            if (!(byte & 0x80)) {
                return true;
            }
        }
        return fail();
    }

    bool take(uint64_t size) {
        if (size > static_cast<uint64_t>(m_end - m_pos)) {
            return fail();
        }
        m_data = m_pos;
        m_size = size;
        m_pos += size;
        return true;
    }

    const uint8_t *m_pos = nullptr;
    const uint8_t *m_end = nullptr;
    const uint8_t *m_data = nullptr;
    size_t m_size = 0;
    uint64_t m_value = 0;
    uint32_t m_field = 0;
    uint8_t m_wireType = 0;
    bool m_ok = true;
};

bool parseHeader(MessageReader header, uint32_t &timestamp) {
    while (header.next()) {
        if (header.isVarint(HEADER_TIMESTAMP)) {
            timestamp = header.value();
        }
    }
    return header.ok();
}

bool parseStopTime(MessageReader stopTime, const std::string &route, const GtfsRealtimeParser::ArrivalCallback &onArrival) {
    std::string stopId;
    uint32_t arrival = 0;
    while (stopTime.next()) {
        if (stopTime.isLength(STOP_TIME_STOP_ID)) {
            stopId = stopTime.string();
        } else if (stopTime.isLength(STOP_TIME_ARRIVAL)) {
            MessageReader event = stopTime.message();
            while (event.next()) {
                if (event.isVarint(STOP_TIME_EVENT_TIME)) {
                    arrival = event.value();
                }
            }
            if (!event.ok()) {
                return false;
            }
        }
    }
    if (stopTime.ok() && !stopId.empty() && arrival != 0) {
        onArrival(stopId, route, arrival);
    }
    return stopTime.ok();
}

bool parseTripUpdate(MessageReader tripUpdate, const GtfsRealtimeParser::ArrivalCallback &onArrival) {
    // Get the route first, field order is not guaranteed
    std::string route;
    MessageReader fields = tripUpdate;
    while (fields.next()) {
        if (fields.isLength(TRIP_UPDATE_TRIP)) {
            MessageReader trip = fields.message();
            while (trip.next()) {
                if (trip.isLength(TRIP_ROUTE_ID)) {
                    route = trip.string();
                }
            }
            if (!trip.ok()) {
                return false;
            }
        }
    }
    if (!fields.ok()) {
        return false;
    }
    while (tripUpdate.next()) {
        if (tripUpdate.isLength(TRIP_UPDATE_STOP_TIME_UPDATE) && !parseStopTime(tripUpdate.message(), route, onArrival)) {
            return false;
        }
    }
    return tripUpdate.ok();
}

bool parseEntity(MessageReader entity, const GtfsRealtimeParser::ArrivalCallback &onArrival) {
    while (entity.next()) {
        if (entity.isLength(ENTITY_TRIP_UPDATE) && !parseTripUpdate(entity.message(), onArrival)) {
            return false;
        }
    }
    return entity.ok();
}

} // namespace

bool GtfsRealtimeParser::parse(const ReadCallback &read, const ArrivalCallback &onArrival, int32_t contentLength) {
    m_timestamp = 0;
    m_skippedEntities = 0;

    std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[MAX_ENTITY_SIZE]);
    if (!buffer) {
        return false;
    }

    const bool lengthKnown = contentLength >= 0;
    uint64_t remaining = lengthKnown ? contentLength : UINT32_MAX;

    auto readExact = [&](uint8_t *target, size_t size) {
        if (size > remaining || read(target, size) != size) {
            return false;
        }
        remaining -= size;
        return true;
    };

    while (remaining > 0) {
        // Field key: all top level fields of a feed are length-delimited
        uint8_t key;
        if (!readExact(&key, 1)) {
            // Without a known length, this is the regular end of the feed
            return !lengthKnown && m_timestamp != 0;
        }
        // Extensions may have larger field numbers, so the key can span multiple bytes
        uint32_t field = key & 0x7F;
        uint8_t byte = key;
        for (int shift = 7; byte & 0x80; shift += 7) {
            if (shift > 28 || !readExact(&byte, 1)) {
                return false;
            }
            field |= static_cast<uint32_t>(byte & 0x7F) << shift;
        }
        if ((field & 7) != WIRE_LENGTH) {
            return false;
        }
        field >>= 3;

        uint64_t size = 0;
        byte = 0x80;
        for (int shift = 0; byte & 0x80; shift += 7) {
            if (shift > 28 || !readExact(&byte, 1)) {
                return false;
            }
            size |= static_cast<uint64_t>(byte & 0x7F) << shift;
        }

        if (size > MAX_ENTITY_SIZE) {
            m_skippedEntities++;
            while (size > 0) {
                size_t chunk = std::min<uint64_t>(size, MAX_ENTITY_SIZE);
                if (!readExact(buffer.get(), chunk)) {
                    return false;
                }
                size -= chunk;
            }
            continue;
        }

        if (!readExact(buffer.get(), size)) {
            return false;
        }
        MessageReader message(buffer.get(), size);
        if (field == FEED_HEADER && !parseHeader(message, m_timestamp)) {
            return false;
        }
        if (field == FEED_ENTITY && !parseEntity(message, onArrival)) {
            return false;
        }
    }
    return m_timestamp != 0;
}

uint32_t GtfsRealtimeParser::getTimestamp() const {
    return m_timestamp;
}

int GtfsRealtimeParser::getSkippedEntities() const {
    return m_skippedEntities;
}
