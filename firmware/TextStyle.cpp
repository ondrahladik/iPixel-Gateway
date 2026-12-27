#include "TextStyle.h"
#include "FontManager.h"
#include <cstring>
#include <initializer_list>

namespace TextStyle {
size_t count(const char* text) {
    size_t n = 0;
    while (FontManager::next(text)) ++n;
    return n;
}

uint32_t color(const ScreenConfig& s, size_t index, size_t total) {
    if (s.textEffect == TextEffect::Gradient && total > 1) {
        uint32_t result = 0;
        for (int shift : {0, 8, 16}) {
            const uint32_t a = (s.color >> shift) & 255, b = (s.effectColor >> shift) & 255;
            result |= ((a * (total - 1 - index) + b * index) / (total - 1)) << shift;
        }
        return result;
    }
    if (s.textEffect == TextEffect::Rainbow && total) {
        const unsigned hue = (index * 1536 / total) % 1536;
        const unsigned v = hue & 255, inv = 255 - v;
        const uint32_t colors[] = {0xff0000u | (v << 8), (inv << 16) | 0x00ff00u,
            0x00ff00u | v, (inv << 8) | 0x0000ffu, (v << 16) | 0x0000ffu, 0xff0000u | inv};
        return colors[hue >> 8];
    }
    return s.color;
}

void draw(Frame& frame, const ScreenConfig& s, int x, int y, int scale, bool bold) {
    if (s.textEffect == TextEffect::None) {
        FontManager::draw(frame, s.text, x, y, scale, s.color, bold, s.lowercase);
        return;
    }
    const size_t total = count(s.text);
    const char* text = s.text;
    size_t index = 0;
    while (*text && x < Frame::width) {
        const char* start = text;
        if (!FontManager::next(text)) break;
        char glyph[5]{};
        const size_t n = text - start;
        if (n > 4) break;
        memcpy(glyph, start, n);
        FontManager::draw(frame, glyph, x, y, scale, color(s, index++, total), bold, s.lowercase);
        x += 6 * scale + (bold ? 1 : 0);
    }
}
}
