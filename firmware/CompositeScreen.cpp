#include "CompositeScreen.h"
#include "ConfigManager.h"
#include "FontManager.h"
#include "TextStyle.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint8_t scrollSteps[] = {0, 1, 2, 4, 8, 12};
struct TinyGlyph { char ch; uint8_t rows[5]; };
constexpr TinyGlyph tiny[] = {
    {'0',{7,5,5,5,7}}, {'1',{2,6,2,2,7}}, {'2',{7,1,7,4,7}},
    {'3',{7,1,7,1,7}}, {'4',{5,5,7,1,1}}, {'5',{7,4,7,1,7}},
    {'6',{7,4,7,5,7}}, {'7',{7,1,2,2,2}}, {'8',{7,5,7,5,7}}, {'9',{7,5,7,1,7}},
    {'-',{0,0,7,0,0}}, {':',{0,2,0,2,0}}, {'.',{0,0,0,0,2}},
    {'C',{7,4,4,4,7}}, {'o',{2,5,2,0,0}},
    {'h',{4,4,6,5,5}}, {'P',{6,5,6,4,4}}, {'a',{0,3,5,5,3}}, {' ',{0,0,0,0,0}}
};
int tinyWidth(const char* text) {
    int width = 0;
    for (const char* c = text; *c; ++c) width += *c == '%' ? 6 : 4;
    return width ? width - 1 : 0;
}
void tinyDraw(Frame& frame, const char* text, int x, uint32_t color) {
    for (; *text; ++text) {
        if (*text == '%') {
            constexpr uint8_t rows[] = {8, 2, 4, 8, 2};
            for (int y = 0; y < 5; ++y) for (int col = 0; col < 5; ++col)
                if (rows[y] & (16 >> col)) frame.pixel(x + col, y + 1, color);
            x += 6;
            continue;
        }
        const TinyGlyph* glyph = nullptr;
        for (const auto& g : tiny) if (g.ch == *text) { glyph = &g; break; }
        if (glyph) for (int y = 0; y < 5; ++y) for (int col = 0; col < 3; ++col)
            if (glyph->rows[y] & (4 >> col)) frame.pixel(x + col, y + 1, color);
        x += 4;
    }
}
}

void CompositeScreen::begin(const ScreenConfig& settings, uint32_t now) {
    config = &settings;
    last = now;
    started = false;
    pausing = false;
    pauseStarted = 0;
    const int width = FontManager::measure(settings.text, 1, settings.font == ScreenFont::Bold);
    period = std::max(width + 16, Frame::width);
    scrolling = settings.scrollLevel > 0 && width > 0 && (settings.scroll || (settings.autoScroll && width > Frame::width));
    x = settings.align == 0 ? 0 : settings.align == 1 ? (Frame::width - width) / 2 : Frame::width - width;
    if (scrolling) x = 0;
}

void CompositeScreen::setReading(const WeatherReading& value, const char* station) {
    reading = value;
    strncpy(source, station ? station : "", sizeof(source) - 1);
    source[sizeof(source) - 1] = 0;
}

void CompositeScreen::setTransport(uint32_t ms, bool ready, bool inFlight, bool waiting) {
    connected = ready;
    transferring = inFlight;
    pending = waiting;
    interval = ready ? std::clamp<uint32_t>((ms ? ms : 265) + 35, 120, 1000) : 250;
}

uint32_t CompositeScreen::effectiveSpeed() const {
    return scrolling ? scrollSteps[config->scrollLevel] * 1000 / interval : 0;
}

uint8_t CompositeScreen::level() const { return scrolling ? config->scrollLevel : 0; }

void CompositeScreen::update(uint32_t now, const std::tm* time) {
    if (time) snprintf(clockText, sizeof(clockText), "%02d:%02d", time->tm_hour, time->tm_min);
    else snprintf(clockText, sizeof(clockText), "--:--");
    const bool same = !strcmp(source, config->station);
    // ASCII 'o' is drawn as a degree sign in the compact font.
    if (!same || !reading.present[0]) snprintf(weatherText[0], sizeof(weatherText[0]), "--oC");
    else if (std::round(reading.temperature * 10) <= -1000)
        snprintf(weatherText[0], sizeof(weatherText[0]), "%.0foC", double(reading.temperature));
    else snprintf(weatherText[0], sizeof(weatherText[0]), "%.1foC", double(reading.temperature));
    if (!same || !reading.present[1]) snprintf(weatherText[1], sizeof(weatherText[1]), "--%%");
    else snprintf(weatherText[1], sizeof(weatherText[1]), "%.0f%%", double(reading.humidity));
    if (!same || !reading.present[2]) snprintf(weatherText[2], sizeof(weatherText[2]), "--hPa");
    else snprintf(weatherText[2], sizeof(weatherText[2]), "%.0fhPa", double(reading.pressure));
    if (!started) { started = true; last = now; return; }
    if (!scrolling || now - last < interval) return;
    if (pausing) {
        if (now - pauseStarted < config->pauseMs) return;
        pausing = false;
    }
    const int position = (std::abs(x) + scrollSteps[config->scrollLevel]) % period;
    x = config->reverseScroll ? position : -position;
    if (!position && config->pauseMs) { pausing = true; pauseStarted = now; }
    last = now;
}

void CompositeScreen::render(Frame& frame) const {
    frame.clear(config->background);
    if (*config->text) {
        TextStyle::draw(frame, *config, x, 7, 1, config->font == ScreenFont::Bold);
        if (scrolling) TextStyle::draw(frame, *config, x + (config->reverseScroll ? -period : period),
                                       7, 1, config->font == ScreenFont::Bold);
    }
    // The top seven rows are reserved for the clock and weather value.
    frame.rect(0, 0, Frame::width, 7, config->background);
    tinyDraw(frame, clockText, 0, config->clockColor);
    constexpr int starts[] = {20, 48, 64}, widths[] = {28, 16, 32};
    for (int i = 0; i < 3; ++i) {
        const int width = tinyWidth(weatherText[i]);
        const int x = i == 2 ? Frame::width - width : starts[i] + (widths[i] - width) / 2 + 3;
        tinyDraw(frame, weatherText[i], x, config->valueColors[i]);
    }
    if (config->showLines) frame.rect(2, 7, Frame::width - 4, 1, config->lineColor);
}
