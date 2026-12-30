#ifndef MOCK_SCREEN_MANAGER_H
#define MOCK_SCREEN_MANAGER_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <string>
#include <vector>

#define NUM_SCREENS 5
#define DEFAULT_FONT 0

enum class Align { MiddleLeft,
                   MiddleCenter };
enum class Layout { Horizontal };

// Records everything that is drawn instead of sending it to the displays
class ScreenManager {
public:
    struct Text {
        int screen;
        std::string text;
        int x;
        int y;
        unsigned int size;
        uint32_t color;
        uint32_t background;
    };
    struct Shape {
        int screen;
        int x;
        int y;
        uint32_t color;
    };

    std::vector<Text> texts;
    std::vector<Shape> rects;
    std::vector<Shape> circles;

    void clearRecords() {
        texts.clear();
        rects.clear();
        circles.clear();
    }

    // All texts of a screen in drawing order, separated by |
    std::string textsOn(int screen) const {
        std::string result;
        for (const Text &text : texts) {
            if (text.screen == screen) {
                result += (result.empty() ? "" : "|") + text.text;
            }
        }
        return result;
    }

    void setFont(int) {}
    void selectScreen(int screen) { m_screen = screen; }
    void setFontColor(uint32_t color, uint32_t background) {
        m_color = color;
        m_background = background;
    }
    // Simplified: every character is half as wide as the font size
    unsigned int calculateFitFontSize(uint32_t width, uint32_t height, Layout, const String &text) {
        return min(height, 2 * width / max(1u, text.length()));
    }
    void drawString(const String &text, int x, int y, unsigned int size, Align, int32_t, int32_t, bool) {
        texts.push_back({m_screen, text.c_str(), x, y, size, m_color, m_background});
    }
    void fillRect(int32_t x, int32_t y, int32_t, int32_t, uint32_t color) { rects.push_back({m_screen, x, y, color}); }
    void fillCircle(int32_t x, int32_t y, int32_t, uint32_t color) { circles.push_back({m_screen, x, y, color}); }
    void drawArc(int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, uint32_t) {}

private:
    int m_screen = -1;
    uint32_t m_color = 0;
    uint32_t m_background = 0;
};

#endif // MOCK_SCREEN_MANAGER_H
