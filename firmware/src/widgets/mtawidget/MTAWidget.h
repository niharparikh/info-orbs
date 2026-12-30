#ifndef MTA_WIDGET_H
#define MTA_WIDGET_H

#include "MTAStationModel.h"
#include "Utils.h"
#include "Widget.h"
#include "config_helper.h"

// Feed for the 1, 2, 3, 4, 5, 6, 7 and S (42 St) lines
#ifndef MTA_FEED_URL
    #define MTA_FEED_URL "https://api-endpoint.mta.info/Dataservice/mtagtfsfeeds/nyct%2Fgtfs"
#endif

// Seconds between updates
#ifndef MTA_UPDATE_INTERVAL
    #define MTA_UPDATE_INTERVAL 20
#endif

#define MTA_MAX_STATIONS NUM_SCREENS

class MTAWidget : public Widget {
public:
    // stations: comma-separated list of STOP_ID:Name (the name is optional)
    MTAWidget(ScreenManager &manager, const String &stations);
    void setup() override;
    void update(bool force = false) override;
    void draw(bool force = false) override;
    void buttonPressed(uint8_t buttonId, ButtonState state) override;
    String getName() override;

private:
    void parseStations(const String &stations);
    bool fetchArrivals();
    bool hasCurrentData() const;
    uint32_t getCurrentTime() const;
    void drawHeader(const String &name);
    void drawHeaderLine(const String &text, int y, int maxWidth, int maxHeight);
    void drawBody(const String *lines, int count);

    const unsigned long m_updateDelay = MTA_UPDATE_INTERVAL * 1000UL;
    const unsigned long m_maxDataAge = 10 * 60 * 1000UL; // Don't show arrivals from data older than 10 minutes
    unsigned long m_lastUpdate = 0;

    // Time of the feed and when we received it, used to calculate the current time
    uint32_t m_feedTimestamp = 0;
    unsigned long m_feedReceived = 0;

    MTAStationModel m_stations[MTA_MAX_STATIONS];
    String m_drawnText[MTA_MAX_STATIONS]; // What is currently on the screens
    int m_stationCount = 0;
};
#endif // MTA_WIDGET_H
