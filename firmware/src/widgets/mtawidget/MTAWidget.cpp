#include "MTAWidget.h"

#include "GtfsRealtimeParser.h"
#include "MTALines.h"
#include <HTTPClient.h>
#include <WiFi.h>

// The displays are round, so the usable width depends on the vertical position
static const int HEADER_HEIGHT = 76;
static const int FIRST_LINE_WIDTH = 120;
static const int SECOND_LINE_WIDTH = 170;
static const int SINGLE_LINE_WIDTH = 150;
static const int MESSAGE_WIDTH = 160;
static const int ROW_Y[MTA_MAX_ROWS] = {106, 146, 186};
static const int BULLET_X = 60;
static const int BULLET_RADIUS = 17;
static const int BULLET_TEXT_WIDTH = 27;
static const int BULLET_TEXT_HEIGHT = 19;
static const int TIME_X = 88;
static const int TIME_WIDTH = 112;
static const int MAX_SINGLE_LINE_CHARS = 12;

static const unsigned long DOWNLOAD_TIMEOUT = 15000;

MTAWidget::MTAWidget(ScreenManager &manager, const String &stations) : Widget(manager) {
    parseStations(stations);
}

void MTAWidget::setup() {
    if (m_stationCount == 0) {
        Serial.println("MTA: No stations configured");
    }
}

void MTAWidget::parseStations(const String &stations) {
    int start = 0;
    while (start < (int) stations.length()) {
        int end = stations.indexOf(',', start);
        if (end < 0) {
            end = stations.length();
        }
        String entry = stations.substring(start, end);
        start = end + 1;

        // STOP_ID:LINES:Name:COLOR
        String parts[4];
        for (int i = 0; i < 4; i++) {
            int separator = i < 3 ? entry.indexOf(':') : -1;
            parts[i] = separator < 0 ? entry : entry.substring(0, separator);
            parts[i].trim();
            entry = separator < 0 ? String("") : entry.substring(separator + 1);
        }
        const String &stopId = parts[0];
        const String &lines = parts[1];
        const String &name = parts[2];
        if (stopId.isEmpty()) {
            continue;
        }
        if (m_stationCount == MTA_MAX_STATIONS) {
            Serial.println("MTA: Too many stations, ignoring the rest");
            return;
        }
        m_stations[m_stationCount].setStopId(stopId);
        m_stations[m_stationCount].setName(name.isEmpty() ? stopId : name);
        m_stations[m_stationCount].setHeaderColor(parseHeaderColor(parts[3]));
        int feedIndex = findFeed(lines);
        m_stations[m_stationCount].setFeedIndex(feedIndex);
        if (feedIndex >= 0) {
            m_feeds[feedIndex].used = true;
        } else {
            Serial.printf("MTA: Unknown line '%s' for stop %s\n", lines.c_str(), stopId.c_str());
        }
        m_stationCount++;
    }
}

// Accepts the lines of a feed (NQRW) or a part of them (R)
int MTAWidget::findFeed(const String &lines) {
    if (lines.isEmpty()) {
        return -1;
    }
    String search = lines;
    search.toUpperCase();
    for (int i = 0; i < (int) MTA_FEED_COUNT; i++) {
        if (String(MTA_FEEDS[i].lines).indexOf(search) >= 0) {
            return i;
        }
    }
    return -1;
}

// Parses a RGB565 hex color (e.g. 0x001F), returns the default color if it is missing or invalid
uint16_t MTAWidget::parseHeaderColor(const String &color) {
    if (color.isEmpty()) {
        return MTA_HEADER_COLOR;
    }
    char *end = nullptr;
    unsigned long value = strtoul(color.c_str(), &end, 16);
    if (end == color.c_str() || *end != '\0' || value > 0xFFFF) {
        Serial.printf("MTA: Invalid header color '%s', using the default\n", color.c_str());
        return MTA_HEADER_COLOR;
    }
    return value;
}

// Returns the most overdue feed, or -1 if all feeds are up to date
int MTAWidget::getNextDueFeed() const {
    int next = -1;
    unsigned long longestWait = 0;
    for (int i = 0; i < (int) MTA_FEED_COUNT; i++) {
        if (!m_feeds[i].used) {
            continue;
        }
        unsigned long wait = m_feeds[i].lastUpdate == 0 ? ULONG_MAX : millis() - m_feeds[i].lastUpdate;
        if (wait >= m_updateDelay && wait > longestWait) {
            longestWait = wait;
            next = i;
        }
    }
    return next;
}

void MTAWidget::update(bool force) {
    if (force) {
        for (FeedState &feed : m_feeds) {
            feed.lastUpdate = 0;
        }
    }
    // Load everything on startup. After that, only load one feed per call to keep the buttons responsive
    int maxFeeds = m_initialUpdateDone ? 1 : MTA_FEED_COUNT;
    m_initialUpdateDone = true;
    for (int i = 0; i < maxFeeds; i++) {
        int feedIndex = getNextDueFeed();
        if (feedIndex < 0) {
            return;
        }
        setBusy(true);
        m_feeds[feedIndex].failed = !fetchFeed(feedIndex);
        setBusy(false);
        m_feeds[feedIndex].lastUpdate = millis();
    }
}

bool MTAWidget::fetchFeed(int feedIndex) {
    const char *feedLines = MTA_FEEDS[feedIndex].lines;
    HTTPClient http;
    http.useHTTP10(true); // Avoid chunked responses, so we can read directly from the connection
    if (!http.begin(MTA_FEEDS[feedIndex].url)) {
        Serial.println("MTA: Unable to connect");
        return false;
    }
#ifdef MTA_API_KEY
    http.addHeader("x-api-key", MTA_API_KEY);
#endif

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("MTA: HTTP request for %s failed (%d) %s\n", feedLines, httpCode, http.errorToString(httpCode).c_str());
        http.end();
        return false;
    }

    for (int i = 0; i < m_stationCount; i++) {
        if (m_stations[i].getFeedIndex() == feedIndex) {
            m_stations[i].beginUpdate();
        }
    }

    auto *stream = http.getStreamPtr();
    unsigned long start = millis();
    // Read in blocks, Stream::readBytes() is slow because it reads single bytes
    auto read = [stream, start](uint8_t *buffer, size_t size) {
        size_t total = 0;
        while (total < size && millis() - start < DOWNLOAD_TIMEOUT) {
            if (stream->available() > 0) {
                int count = stream->read(buffer + total, size - total);
                if (count > 0) {
                    total += count;
                    continue;
                }
            }
            if (!stream->connected()) {
                break;
            }
            delay(1);
        }
        return total;
    };

    GtfsRealtimeParser parser;
    auto onArrival = [this, &parser, feedIndex](const std::string &stopId, const std::string &route, uint32_t arrival) {
        if (arrival < parser.getTimestamp()) {
            // Already departed
            return;
        }
        for (int i = 0; i < m_stationCount; i++) {
            if (m_stations[i].getFeedIndex() == feedIndex && m_stations[i].getStopId() == stopId.c_str()) {
                m_stations[i].addArrival(route.c_str(), arrival);
            }
        }
    };

    bool success = parser.parse(read, onArrival, http.getSize());
    http.end();

    if (parser.getSkippedEntities() > 0) {
        Serial.printf("MTA: Skipped %d oversized entities\n", parser.getSkippedEntities());
    }
    if (!success) {
        Serial.printf("MTA: Feed %s is incomplete or invalid\n", feedLines);
        return false;
    }

    for (int i = 0; i < m_stationCount; i++) {
        if (m_stations[i].getFeedIndex() == feedIndex) {
            m_stations[i].commitUpdate();
        }
    }
    FeedState &feed = m_feeds[feedIndex];
    feed.timestamp = parser.getTimestamp();
    feed.received = millis();
    Serial.printf("MTA: Updated %s in %lu ms\n", feedLines, feed.received - start);
    return true;
}

bool MTAWidget::hasCurrentData(const FeedState &feed) const {
    return feed.timestamp != 0 && (millis() - feed.received) < m_maxDataAge;
}

uint32_t MTAWidget::getCurrentTime(const FeedState &feed) const {
    // GlobalTime includes the local timezone offset, but we need UTC
    return feed.timestamp + (millis() - feed.received) / 1000;
}

void MTAWidget::draw(bool force) {
    m_manager.setFont(DEFAULT_FONT);
    for (int i = 0; i < m_stationCount; i++) {
        MTAArrivalRow rows[MTA_MAX_ROWS];
        int count = 0;
        String message;
        uint32_t messageColor = TFT_WHITE;
        int feedIndex = m_stations[i].getFeedIndex();
        if (feedIndex < 0) {
            message = "Check line";
            messageColor = TFT_RED;
        } else if (m_feeds[feedIndex].failed) {
            message = "Feed error";
            messageColor = TFT_RED;
        } else if (hasCurrentData(m_feeds[feedIndex])) {
            count = m_stations[i].getArrivalRows(rows, getCurrentTime(m_feeds[feedIndex]));
            if (count == 0) {
                message = "No ETA";
            }
        } else {
            message = "No data";
        }

        String text = message;
        for (int row = 0; row < count; row++) {
            text = text + rows[row].route + " " + rows[row].time + "\n";
        }
        if (!force && text == m_drawnText[i]) {
            continue;
        }

        m_manager.selectScreen(i);
        if (force || m_drawnText[i].isEmpty()) {
            drawHeader(m_stations[i]);
        }
        clearBody();
        if (count > 0) {
            drawRows(rows, count);
        } else {
            drawMessage(message, messageColor);
        }
        m_drawnText[i] = text;
    }
}

void MTAWidget::drawHeader(const MTAStationModel &station) {
    const String &name = station.getName();
    m_manager.fillRect(0, 0, ScreenWidth, HEADER_HEIGHT, station.getHeaderColor());
    m_manager.setFontColor(TFT_WHITE, station.getHeaderColor());

    // Find the best position to split the name into two lines
    int split = -1;
    int lastSpace = name.lastIndexOf(' ');
    String lastWord = name.substring(lastSpace + 1);
    if (lastSpace > 0 && (lastWord.equalsIgnoreCase("uptown") || lastWord.equalsIgnoreCase("downtown"))) {
        split = lastSpace;
    } else if ((int) name.length() > MAX_SINGLE_LINE_CHARS) {
        // Both lines should be equally full, the second line has more space
        int bestFill = INT_MAX;
        for (int pos = name.indexOf(' '); pos > 0; pos = name.indexOf(' ', pos + 1)) {
            int fill = max(pos * SECOND_LINE_WIDTH, ((int) name.length() - pos - 1) * FIRST_LINE_WIDTH);
            if (fill < bestFill) {
                bestFill = fill;
                split = pos;
            }
        }
    }

    if (split > 0) {
        drawHeaderLine(name.substring(0, split), 30, FIRST_LINE_WIDTH, 20);
        drawHeaderLine(name.substring(split + 1), 57, SECOND_LINE_WIDTH, 20);
    } else {
        drawHeaderLine(name, 44, SINGLE_LINE_WIDTH, 26);
    }
}

void MTAWidget::drawHeaderLine(const String &text, int y, int maxWidth, int maxHeight) {
    // Limit the height by a fixed text, otherwise names with descenders (like the p in Uptown) would get a smaller font
    unsigned int heightSize = m_manager.calculateFitFontSize(ScreenWidth, maxHeight, Layout::Horizontal, "Ag");
    unsigned int widthSize = m_manager.calculateFitFontSize(maxWidth, ScreenHeight, Layout::Horizontal, text);
    m_manager.drawString(text, ScreenCenterX, y, min(heightSize, widthSize), Align::MiddleCenter, -1, -1, false);
}

void MTAWidget::clearBody() {
    m_manager.fillRect(0, HEADER_HEIGHT, ScreenWidth, ScreenHeight - HEADER_HEIGHT, TFT_BLACK);
}

void MTAWidget::drawMessage(const String &message, uint32_t color) {
    m_manager.setFontColor(color, TFT_BLACK);
    // Use the same font size for all messages, based on the longest one
    unsigned int fontSize = m_manager.calculateFitFontSize(MESSAGE_WIDTH, 28, Layout::Horizontal, "Check line");
    m_manager.drawString(message, ScreenCenterX, ROW_Y[1], fontSize, Align::MiddleCenter, -1, -1, false);
}

void MTAWidget::drawRows(const MTAArrivalRow *rows, int count) {
    for (int i = 0; i < count; i++) {
        int y = ROW_Y[i];
        if (count == 1) {
            y = ROW_Y[1];
        } else if (count == 2) {
            // Two arrivals are spread like the first and last of three
            y = ROW_Y[i * 2];
        }
        drawRow(rows[i], y);
    }
}

void MTAWidget::drawRow(const MTAArrivalRow &row, int y) {
    // Unknown routes are shown in gray with their ID
    const char *label = row.route.c_str();
    uint16_t color = MTA_GRAY;
    uint16_t textColor = MTA_WHITE;
    for (const MTALine &line : MTA_LINES) {
        if (row.route == line.route) {
            label = line.label;
            color = line.color;
            textColor = line.textColor;
            break;
        }
    }

    // fillCircle() has rough edges, so draw a smooth ring around it
    m_manager.drawArc(BULLET_X, y, BULLET_RADIUS, BULLET_RADIUS - 3, 0, 360, color, TFT_BLACK);
    m_manager.fillCircle(BULLET_X, y, BULLET_RADIUS - 2, color);

    // Base the height on a fixed text, so all single letters have the same size
    unsigned int heightSize = m_manager.calculateFitFontSize(ScreenWidth, BULLET_TEXT_HEIGHT, Layout::Horizontal, "8");
    unsigned int widthSize = m_manager.calculateFitFontSize(BULLET_TEXT_WIDTH, ScreenHeight, Layout::Horizontal, label);
    m_manager.setFontColor(textColor, color);
    m_manager.drawString(label, BULLET_X, y, min(heightSize, widthSize), Align::MiddleCenter, -1, -1, false);

    // Same font size for all times, only 100 minutes or more need a smaller one
    const String longestTime = row.time.length() > 6 ? row.time : String("88 min");
    unsigned int timeSize = m_manager.calculateFitFontSize(TIME_WIDTH, 28, Layout::Horizontal, longestTime);
    m_manager.setFontColor(TFT_WHITE, TFT_BLACK);
    m_manager.drawString(row.time, TIME_X, y, timeSize, Align::MiddleLeft, -1, -1, false);
}

void MTAWidget::buttonPressed(uint8_t buttonId, ButtonState state) {
    if (buttonId == BUTTON_OK && state == BTN_SHORT) {
        update(true);
    }
}

String MTAWidget::getName() {
    return "MTA";
}
