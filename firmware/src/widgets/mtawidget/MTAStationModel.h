#ifndef MTA_STATION_MODEL_H
#define MTA_STATION_MODEL_H

#include <Arduino.h>

#define MTA_MAX_ARRIVALS 6 // Arrivals to remember, so later trains can move up between updates
#define MTA_MAX_ROWS 3 // Arrivals to display

struct MTAArrivalRow {
    String route;
    String time;
};

class MTAStationModel {
public:
    void setStopId(const String &stopId);
    const String &getStopId() const;
    void setName(const String &name);
    const String &getName() const;
    void setHeaderColor(uint16_t color);
    uint16_t getHeaderColor() const;
    void setFeedIndex(int feedIndex);
    int getFeedIndex() const; // Index in MTA_FEEDS, -1 if the line is unknown

    // New arrivals are collected separately and only replace the current ones on commit
    void beginUpdate();
    void addArrival(const String &route, uint32_t time);
    void commitUpdate();

    // Gets the next arrivals to display and returns their number
    int getArrivalRows(MTAArrivalRow (&rows)[MTA_MAX_ROWS], uint32_t now) const;

private:
    struct Arrival {
        uint32_t time = 0;
        String route;
    };

    String m_stopId;
    String m_name;
    uint16_t m_headerColor = 0;
    int m_feedIndex = -1;
    Arrival m_arrivals[MTA_MAX_ARRIVALS]; // sorted by time
    int m_arrivalCount = 0;
    Arrival m_pending[MTA_MAX_ARRIVALS]; // sorted by time
    int m_pendingCount = 0;
};

#endif // MTA_STATION_MODEL_H
