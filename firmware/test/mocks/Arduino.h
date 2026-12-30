#ifndef MOCK_ARDUINO_H
#define MOCK_ARDUINO_H

// Small replacement for the parts of the Arduino core that are needed by the tested code

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

using std::max;
using std::min;

#define LOW 0
#define HIGH 1
#define INPUT_PULLDOWN 9

// Time only advances if a test (or delay()) changes it
inline unsigned long &mockMillis() {
    static unsigned long now = 0;
    return now;
}

inline unsigned long millis() { return mockMillis(); }
inline void delay(unsigned long ms) { mockMillis() += ms; }
inline void digitalWrite(uint8_t, uint8_t) {}

class String {
public:
    String(const char *text = "") : m_text(text) {}
    explicit String(unsigned int value) : m_text(std::to_string(value)) {}

    unsigned int length() const { return m_text.length(); }
    bool isEmpty() const { return m_text.empty(); }
    const char *c_str() const { return m_text.c_str(); }

    int indexOf(char c, unsigned int from = 0) const { return toIndex(m_text.find(c, from)); }
    int indexOf(const String &text) const { return toIndex(m_text.find(text.m_text)); }
    int lastIndexOf(char c) const { return toIndex(m_text.rfind(c)); }

    String substring(unsigned int from) const { return substring(from, length()); }
    String substring(unsigned int from, unsigned int to) const {
        return from >= length() ? String() : String(m_text.substr(from, to - from).c_str());
    }

    void trim() {
        while (!m_text.empty() && isspace((unsigned char) m_text.back())) {
            m_text.pop_back();
        }
        while (!m_text.empty() && isspace((unsigned char) m_text.front())) {
            m_text.erase(0, 1);
        }
    }

    void toUpperCase() {
        for (char &c : m_text) {
            c = toupper((unsigned char) c);
        }
    }

    bool equalsIgnoreCase(const String &other) const {
        String a = *this;
        String b = other;
        a.toUpperCase();
        b.toUpperCase();
        return a == b;
    }

    bool operator==(const String &other) const { return m_text == other.m_text; }
    bool operator==(const char *other) const { return m_text == other; }

    friend String operator+(const String &a, const String &b) { return String((a.m_text + b.m_text).c_str()); }

private:
    static int toIndex(size_t pos) { return pos == std::string::npos ? -1 : (int) pos; }

    std::string m_text;
};

// Discards all output, so it doesn't get mixed up with the test results
class MockSerial {
public:
    void println(const char *) {}
    template <typename... Args>
    void printf(const char *, Args...) {}
};

static MockSerial Serial;

#endif // MOCK_ARDUINO_H
