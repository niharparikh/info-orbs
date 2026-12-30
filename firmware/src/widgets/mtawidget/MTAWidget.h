#ifndef MTA_WIDGET_H
#define MTA_WIDGET_H

#include "MTAFeeds.h"
#include "MTAStationModel.h"
#include "Utils.h"
#include "Widget.h"
#include "config_helper.h"

// Seconds between updates
#ifndef MTA_UPDATE_INTERVAL
    #define MTA_UPDATE_INTERVAL 20
#endif

// Background color of the station name (RGB565) for stations without their own color, defaults to dark grey
#ifndef MTA_HEADER_COLOR
    #define MTA_HEADER_COLOR 0x4208
#endif

#define MTA_MAX_STATIONS NUM_SCREENS

class MTAWidget : public Widget {
public:
    // stations: comma-separated list of STOP_ID:LINES:Name:COLOR (name and color are optional), see MTA_FEEDS for LINES
    MTAWidget(ScreenManager &manager, const String &stations);
    void setup() override;
    void update(bool force = false) override;
    void draw(bool force = false) override;
    void buttonPressed(uint8_t buttonId, ButtonState state) override;
    String getName() override;

private:
    struct FeedState {
        bool used = false; // Only feeds of configured stations are downloaded
        bool failed = false; // The last update was not successful
        unsigned long lastUpdate = 0;
        // Time of the feed and when we received it, used to calculate the current time
        uint32_t timestamp = 0;
        unsigned long received = 0;
    };

    void parseStations(const String &stations);
    static int findFeed(const String &lines);
    static uint16_t parseHeaderColor(const String &color);
    int getNextDueFeed() const;
    bool fetchFeed(int feedIndex);
    bool hasCurrentData(const FeedState &feed) const;
    uint32_t getCurrentTime(const FeedState &feed) const;
    void drawHeader(const MTAStationModel &station);
    void drawHeaderLine(const String &text, int y, int maxWidth, int maxHeight);
    void clearBody();
    void drawMessage(const String &message, uint32_t color);
    void drawRows(const MTAArrivalRow *rows, int count);
    void drawRow(const MTAArrivalRow &row, int y);

    const unsigned long m_updateDelay = MTA_UPDATE_INTERVAL * 1000UL;
    const unsigned long m_maxDataAge = 10 * 60 * 1000UL; // Don't show arrivals from data older than 10 minutes
    bool m_initialUpdateDone = false;

    FeedState m_feeds[MTA_FEED_COUNT];

    MTAStationModel m_stations[MTA_MAX_STATIONS];
    String m_drawnText[MTA_MAX_STATIONS]; // What is currently on the screens
    int m_stationCount = 0;
};
#endif // MTA_WIDGET_H
