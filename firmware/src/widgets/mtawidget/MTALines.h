#ifndef MTA_LINES_H
#define MTA_LINES_H

#include <Arduino.h>

struct MTALine {
    const char *route; // Route ID in the realtime feed
    const char *label;
    uint16_t color;
    uint16_t textColor;
};

#define MTA_RGB565(rgb) (uint16_t)((((rgb) >> 8) & 0xF800) | (((rgb) >> 5) & 0x07E0) | (((rgb) >> 3) & 0x001F))

#define MTA_WHITE 0xFFFF
#define MTA_BLACK 0x0000
#define MTA_GRAY MTA_RGB565(0x808183)

// Colors as shown on https://api.mta.info/#/subwayRealTimeFeeds
static const MTALine MTA_LINES[] = {
    {"1", "1", MTA_RGB565(0xDB473A), MTA_WHITE},
    {"2", "2", MTA_RGB565(0xDB473A), MTA_WHITE},
    {"3", "3", MTA_RGB565(0xDB473A), MTA_WHITE},
    {"4", "4", MTA_RGB565(0x409147), MTA_WHITE},
    {"5", "5", MTA_RGB565(0x409147), MTA_WHITE},
    {"5X", "5X", MTA_RGB565(0x409147), MTA_WHITE},
    {"6", "6", MTA_RGB565(0x409147), MTA_WHITE},
    {"6X", "6X", MTA_RGB565(0x409147), MTA_WHITE},
    {"7", "7", MTA_RGB565(0xAB3EA8), MTA_WHITE},
    {"7X", "7X", MTA_RGB565(0xAB3EA8), MTA_WHITE},
    {"GS", "S", MTA_GRAY, MTA_WHITE}, // 42 St shuttle
    {"A", "A", MTA_RGB565(0x1538A0), MTA_WHITE},
    {"C", "C", MTA_RGB565(0x1538A0), MTA_WHITE},
    {"E", "E", MTA_RGB565(0x1538A0), MTA_WHITE},
    {"H", "SR", MTA_GRAY, MTA_WHITE}, // Rockaway Park shuttle
    {"B", "B", MTA_RGB565(0xED6D34), MTA_WHITE},
    {"D", "D", MTA_RGB565(0xED6D34), MTA_WHITE},
    {"F", "F", MTA_RGB565(0xED6D34), MTA_WHITE},
    {"FX", "FX", MTA_RGB565(0xED6D34), MTA_WHITE},
    {"M", "M", MTA_RGB565(0xED6D34), MTA_WHITE},
    {"FS", "SF", MTA_GRAY, MTA_WHITE}, // Franklin Av shuttle
    {"G", "G", MTA_RGB565(0x80BC56), MTA_WHITE},
    {"J", "J", MTA_RGB565(0x92683C), MTA_WHITE},
    {"Z", "Z", MTA_RGB565(0x92683C), MTA_WHITE},
    {"N", "N", MTA_RGB565(0xF4CE47), MTA_BLACK},
    {"Q", "Q", MTA_RGB565(0xF4CE47), MTA_BLACK},
    {"R", "R", MTA_RGB565(0xF4CE47), MTA_BLACK},
    {"W", "W", MTA_RGB565(0xF4CE47), MTA_BLACK},
    {"L", "L", MTA_RGB565(0xA7A9AC), MTA_WHITE},
    {"SI", "SIR", MTA_RGB565(0x3376C0), MTA_WHITE},
};

#endif // MTA_LINES_H
