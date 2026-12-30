#ifndef MTA_FEEDS_H
#define MTA_FEEDS_H

#define MTA_FEED_URL_BASE "https://api-endpoint.mta.info/Dataservice/mtagtfsfeeds/nyct%2Fgtfs"

struct MTAFeed {
    const char *lines;
    const char *url;
};

// Realtime feeds as listed on https://api.mta.info/#/subwayRealTimeFeeds
static const MTAFeed MTA_FEEDS[] = {
    {"1234567S", MTA_FEED_URL_BASE}, // S is the 42 St shuttle
    {"ACE", MTA_FEED_URL_BASE "-ace"}, // includes the Rockaway Park shuttle
    {"BDFM", MTA_FEED_URL_BASE "-bdfm"}, // includes the Franklin Av shuttle
    {"G", MTA_FEED_URL_BASE "-g"},
    {"JZ", MTA_FEED_URL_BASE "-jz"},
    {"NQRW", MTA_FEED_URL_BASE "-nqrw"},
    {"L", MTA_FEED_URL_BASE "-l"},
    {"SIR", MTA_FEED_URL_BASE "-si"}, // Staten Island Railway
};

#define MTA_FEED_COUNT (sizeof(MTA_FEEDS) / sizeof(MTA_FEEDS[0]))

#endif // MTA_FEEDS_H
