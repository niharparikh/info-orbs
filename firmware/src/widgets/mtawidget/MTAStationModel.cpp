#include "MTAStationModel.h"

void MTAStationModel::setStopId(const String &stopId) {
    m_stopId = stopId;
}

const String &MTAStationModel::getStopId() const {
    return m_stopId;
}

void MTAStationModel::setName(const String &name) {
    m_name = name;
}

const String &MTAStationModel::getName() const {
    return m_name;
}

void MTAStationModel::setHeaderColor(uint16_t color) {
    m_headerColor = color;
}

uint16_t MTAStationModel::getHeaderColor() const {
    return m_headerColor;
}

void MTAStationModel::setFeedIndex(int feedIndex) {
    m_feedIndex = feedIndex;
}

int MTAStationModel::getFeedIndex() const {
    return m_feedIndex;
}

void MTAStationModel::beginUpdate() {
    m_pendingCount = 0;
}

void MTAStationModel::addArrival(const String &route, uint32_t time) {
    int pos = m_pendingCount;
    while (pos > 0 && m_pending[pos - 1].time > time) {
        pos--;
    }
    if (pos >= MTA_MAX_ARRIVALS) {
        // Later than everything we have
        return;
    }
    if (m_pendingCount < MTA_MAX_ARRIVALS) {
        m_pendingCount++;
    }
    for (int i = m_pendingCount - 1; i > pos; i--) {
        m_pending[i] = m_pending[i - 1];
    }
    m_pending[pos].time = time;
    m_pending[pos].route = route;
}

void MTAStationModel::commitUpdate() {
    for (int i = 0; i < m_pendingCount; i++) {
        m_arrivals[i] = m_pending[i];
    }
    m_arrivalCount = m_pendingCount;
}

int MTAStationModel::getArrivalRows(MTAArrivalRow (&rows)[MTA_MAX_ROWS], uint32_t now) const {
    int count = 0;
    for (int i = 0; i < m_arrivalCount && count < MTA_MAX_ROWS; i++) {
        if (m_arrivals[i].time < now) {
            // Already departed
            continue;
        }
        uint32_t minutes = (m_arrivals[i].time - now) / 60;
        rows[count].route = m_arrivals[i].route;
        rows[count].time = minutes == 0 ? String("Now") : String(minutes) + " min";
        count++;
    }
    return count;
}
