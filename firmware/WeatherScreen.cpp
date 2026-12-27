#include "WeatherScreen.h"
#include "ConfigManager.h"
#include <cstdio>
#include <cstring>
#include <cmath>

namespace {
// Three-column, five-row glyphs. Each row is a three-bit mask.
struct Glyph { char ch; uint8_t rows[5]; };
constexpr Glyph glyphs[] = {
    {'0',{7,5,5,5,7}}, {'1',{2,6,2,2,7}}, {'2',{7,1,7,4,7}},
    {'3',{7,1,7,1,7}}, {'4',{5,5,7,1,1}}, {'5',{7,4,7,1,7}},
    {'6',{7,4,7,5,7}}, {'7',{7,1,2,2,2}}, {'8',{7,5,7,5,7}},
    {'9',{7,5,7,1,7}}, {'-',{0,0,7,0,0}}, {'.',{0,0,0,0,4}},
    {'A',{2,5,7,5,5}}, {'E',{7,4,6,4,7}}, {'H',{5,5,7,5,5}},
    {'K',{5,5,6,5,5}}, {'L',{4,4,4,4,7}}, {'O',{7,5,5,5,7}},
    {'P',{7,5,7,4,4}}, {'R',{7,5,7,6,5}}, {'S',{7,4,7,1,7}},
    {'T',{7,2,2,2,2}}, {'V',{5,5,5,5,2}}
};

void centered(Frame& frame, const char* text, int left, int width, int y, int height,
              int maxScale, uint32_t color) {
    if (!*text) return;
    // A one-column decimal point has the same gap on both sides.
    int span = -1;
    for (const char* c = text; *c; ++c) span += *c == '.' ? 2 : 4;
    int scale = maxScale;
    while (scale > 1 && span * scale > width) --scale;
    const int pixels = span * scale <= width ? span * scale : width;
    const int start = left + (width - pixels) / 2;
    int column = 0;
    for (const char* c = text; *c; ++c) {
        const Glyph* glyph = nullptr;
        for (const auto& g : glyphs) if (g.ch == *c) { glyph = &g; break; }
        if (glyph) for (int row = 0; row < 5; ++row) for (int col = 0; col < 3; ++col) {
            if (!(glyph->rows[row] & (4 >> col))) continue;
            const int a = (column + col) * pixels / span;
            const int b = (column + col + 1) * pixels / span;
            const int top = row * height / 5, bottom = (row + 1) * height / 5;
            frame.rect(start + a, y + top, b - a, bottom - top, color);
        }
        column += *c == '.' ? 2 : 4;
    }
}
}

void WeatherScreen::begin(const ScreenConfig& settings, uint32_t) { config = &settings; }
void WeatherScreen::setReading(const WeatherReading& value, const char* station) {
    reading = value;
    strncpy(source, station ? station : "", sizeof(source) - 1);
    source[sizeof(source) - 1] = 0;
}
void WeatherScreen::render(Frame& frame) const {
    draw(frame, *config, !strcmp(source, config->station) ? reading : WeatherReading{});
}

void WeatherScreen::draw(Frame& frame, const ScreenConfig& cfg, const WeatherReading& reading) {
    frame.clear(cfg.background);
    const char* labels[] = {"TEPL", "VLHK", "TLAK"};
    const float values[] = {reading.temperature, reading.humidity, reading.pressure};
    for (int i = 0; i < 3; ++i) {
        const int left = i * 32 + 1;
        centered(frame, labels[i], left, 30, 0, 5, 1, cfg.labelColors[i]);
        char number[16] = "--";
        if (reading.present[i]) {
            if (i == 0 && std::round(values[i] * 10) <= -100)
                snprintf(number, sizeof(number), "%ld", std::lround(values[i]));
            else if (i == 0) snprintf(number, sizeof(number), "%.1f", double(values[i]));
            else snprintf(number, sizeof(number), "%.0f", double(values[i]));
        }
        centered(frame, number, left, 30, 6, 10, 2, cfg.valueColors[i]);
    }
    if (cfg.showLines) {
        frame.rect(31, 2, 1, 12, cfg.lineColor);
        frame.rect(63, 2, 1, 12, cfg.lineColor);
    }
}
