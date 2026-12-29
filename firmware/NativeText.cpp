#include "NativeText.h"
#include "ConfigManager.h"
#include "FontManager.h"
#include "IPixelProtocol.h"
#include "TextStyle.h"
#include <algorithm>
#include <cstring>

namespace {
int scaleFor(const ScreenConfig& s) {
    return s.scale ? s.scale : (FontManager::measure(s.text, 2, s.font == ScreenFont::Bold) <= Frame::width ? 2 : 1);
}
void le(uint8_t* dest, uint32_t value, size_t n) {
    for (size_t i = 0; i < n; ++i) dest[i] = value >> (8 * i);
}
constexpr size_t MaxPacket = 12 * 1024;
constexpr size_t MaxGlyphs = 500;
size_t glyphCount(const ScreenConfig& s) {
    size_t count = 0;
    const char* text = s.text;
    while (*text && count < 240 && FontManager::next(text)) ++count;
    return count;
}
size_t paddedCount(const ScreenConfig& s, size_t count, int width) {
    if ((!s.singlePass && !s.nativeGap) || !s.nativeScroll || !count) return count;
    const size_t limit = std::min(MaxGlyphs, (MaxPacket - 29) / (4 + width * 2));
    return count + std::min<size_t>(256, limit > count ? limit - count : 0);
}
void rgb(uint8_t* dest, uint32_t color) {
    dest[0] = color >> 16;
    dest[1] = color >> 8;
    dest[2] = color;
}
}

size_t NativeText::capacity(const ScreenConfig& s) {
    const int width = scaleFor(s) == 2 ? 16 : 8;
    const size_t count = paddedCount(s, glyphCount(s), width);
    return 29 + count * (4 + width * 2);
}

size_t NativeText::encode(const ScreenConfig& s, Frame& scratch, uint8_t* out, size_t room) {
    const size_t size = capacity(s);
    if (!out || size <= 29 || room < size || size > 12 * 1024) return 0;
    const int scale = scaleFor(s), width = scale == 2 ? 16 : 8;
    const bool bold = s.font == ScreenFont::Bold;
    uint8_t* p = out + 15;
    uint8_t* count = p;
    p += 2;
    *p++ = 1;
    *p++ = 1;
    *p++ = s.reverseScroll ? 2 : 1;
    *p++ = std::clamp<int>((s.speed * 100 + 60) / 120, 1, 100);
    *p++ = s.textEffect == TextEffect::None ? 1 : 0;
    rgb(p, s.color); p += 3;
    *p++ = 1;
    rgb(p, s.background); p += 3;
    uint16_t chars = 0;
    const char* starts[241];
    const char* text = s.text;
    while (*text && chars < 240) {
        starts[chars++] = text;
        if (!FontManager::next(text)) return 0;
    }
    const size_t original = chars;
    const size_t total = paddedCount(s, original, width);
    for (size_t i = 0; i < total; ++i) {
        const size_t index = s.reverseScroll ? total - 1 - i : i;
        scratch.clear(0);
        if (index < original) {
            const char* start = starts[index];
            text = start;
            FontManager::next(text);
            char glyph[5]{};
            const size_t n = text - start;
            if (n > 4) return 0;
            memcpy(glyph, start, n);
            FontManager::draw(scratch, glyph, 0, (16 - (2 + 7 * scale)) / 2, scale, 0xffffff, bold, s.lowercase);
        }
        *p++ = width == 16 ? 1 : 0;
        rgb(p, index < original ? TextStyle::color(s, index, original) : s.color); p += 3;
        for (int y = 0; y < 16; ++y) {
            for (int block = 0; block < width / 8; ++block) {
                uint8_t bits = 0;
                for (int x = 0; x < 8; ++x)
                    if (scratch.rgb[(y * Frame::width + block * 8 + x) * 3]) bits |= 1u << x;
                *p++ = bits;
            }
        }
    }
    le(count, total, 2);
    le(out, size, 2);
    out[2] = 0; out[3] = 1; out[4] = 0;
    le(out + 5, size - 15, 4);
    le(out + 9, IPixelProtocol::crc32(out + 15, size - 15), 4);
    out[13] = 0;
    out[14] = IPixelProtocol::transientSlot;
    return size;
}
