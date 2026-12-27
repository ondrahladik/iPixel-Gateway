#include "ClockScreen.h"
#include "ConfigManager.h"
#include "FontManager.h"

void ClockScreen::begin(const ScreenConfig& settings, uint32_t) { config = &settings; }

void ClockScreen::update(uint32_t, const std::tm* time) {
    valid = time != nullptr;
    if (valid) local = *time;
}

void ClockScreen::render(Frame& frame) const {
    draw(frame, valid ? &local : nullptr, *config);
}

void ClockScreen::draw(Frame& frame, const std::tm* time, const ScreenConfig& settings) {
    frame.clear(settings.background);
    const uint32_t color = settings.color;
    constexpr uint8_t segments[] = {0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    const int hour = time ? time->tm_hour : 0;
    const int minute = time ? time->tm_min : 0;
    const int second = time ? time->tm_sec : 0;
    const int digits[] = {hour/10,hour%10,minute/10,minute%10,second/10,second%10};
    const int xPos[] = {1,16,33,48,65,80};
    for (int i = 0; i < 6; ++i) {
        const int x = xPos[i];
        if (settings.font == ScreenFont::Bitmap && time) {
            const char glyph[] = {static_cast<char>('0' + digits[i]), 0};
            FontManager::draw(frame, glyph, x + 1, -1, 2, color, true);
            continue;
        }
        const auto mask = time ? segments[digits[i]] : 0x40;
        if (mask & 1) frame.rect(x+2,1,10,2,color);
        if (mask & 2) frame.rect(x+12,3,2,4,color);
        if (mask & 4) frame.rect(x+12,9,2,4,color);
        if (mask & 8) frame.rect(x+2,13,10,2,color);
        if (mask & 16) frame.rect(x,9,2,4,color);
        if (mask & 32) frame.rect(x,3,2,4,color);
        if (mask & 64) frame.rect(x+2,7,10,2,color);
    }
    if (!settings.blink || !time || second % 2 == 0) {
        const uint32_t separator = settings.colonColor == ScreenConfig::InheritColor ? color : settings.colonColor;
        for (int x : {31,63}) {
            frame.rect(x,4,2,2,separator);
            frame.rect(x,10,2,2,separator);
        }
    }
}
