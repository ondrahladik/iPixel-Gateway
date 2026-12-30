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

namespace {
using Sink = NativeText::Sink;
void makeHeader(const ScreenConfig& s, uint8_t* out, size_t size, size_t total) {
    le(out, size, 2);
    out[2] = 0; out[3] = 1; out[4] = 0;
    le(out + 5, size - 15, 4);
    le(out + 9, 0, 4);
    out[13] = 0;
    out[14] = IPixelProtocol::transientSlot;
    le(out + 15, total, 2);
    out[17] = 1; out[18] = 1;
    out[19] = s.reverseScroll ? 2 : 1;
    out[20] = std::clamp<int>((s.speed * 100 + 60) / 120, 1, 100);
    out[21] = s.textEffect == TextEffect::None ? 1 : 0;
    rgb(out + 22, s.color);
    out[25] = 1;
    rgb(out + 26, s.background);
}

bool emitGlyphs(const ScreenConfig& s, Frame& scratch, Sink sink, void* context) {
    const int scale = scaleFor(s), width = scale == 2 ? 16 : 8;
    const bool bold = s.font == ScreenFont::Bold;
    const char* starts[240];
    const char* text = s.text;
    size_t original = 0;
    while (*text && original < 240) {
        starts[original++] = text;
        if (!FontManager::next(text)) return false;
    }
    const size_t total = paddedCount(s, original, width);
    for (size_t i = 0; i < total; ++i) {
        const size_t index = s.reverseScroll ? total - 1 - i : i;
        uint8_t glyphBytes[36]{};
        glyphBytes[0] = width == 16 ? 1 : 0;
        rgb(glyphBytes + 1, index < original ? TextStyle::color(s, index, original) : s.color);
        if (index < original) {
            scratch.clear(0);
            const char* start = starts[index];
            text = start;
            FontManager::next(text);
            char glyph[5]{};
            const size_t n = text - start;
            if (n > 4) return false;
            memcpy(glyph, start, n);
            FontManager::draw(scratch, glyph, 0, (16 - (2 + 7 * scale)) / 2, scale, 0xffffff, bold, s.lowercase);
            for (int y = 0; y < 16; ++y)
                for (int block = 0; block < width / 8; ++block)
                    for (int x = 0; x < 8; ++x)
                        if (scratch.rgb[(y * Frame::width + block * 8 + x) * 3])
                            glyphBytes[4 + y * (width / 8) + block] |= 1u << x;
        }
        if (!sink(context, glyphBytes, 4 + width * 2)) return false;
    }
    return true;
}

bool checksum(void* context, const uint8_t* bytes, size_t count) {
    auto& crc = *static_cast<uint32_t*>(context);
    while (count--) {
        crc ^= *bytes++;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return true;
}
}

bool NativeText::stream(const ScreenConfig& s, Frame& scratch, Sink sink, void* context) {
    const size_t size = capacity(s);
    if (!sink || size <= 29 || size > MaxPacket) return false;
    const int width = scaleFor(s) == 2 ? 16 : 8;
    uint8_t header[29]{};
    makeHeader(s, header, size, paddedCount(s, glyphCount(s), width));
    uint32_t crc = 0xffffffffu;
    checksum(&crc, header + 15, 14);
    if (!emitGlyphs(s, scratch, checksum, &crc)) return false;
    le(header + 9, ~crc, 4);
    return sink(context, header, sizeof(header)) && emitGlyphs(s, scratch, sink, context);
}

size_t NativeText::encode(const ScreenConfig& s, Frame& scratch, uint8_t* out, size_t room) {
    const size_t size = capacity(s);
    if (!out || room < size) return 0;
    struct Buffer { uint8_t* data; size_t remaining; } buffer{out, room};
    const auto copy = [](void* context, const uint8_t* bytes, size_t count) {
        auto& b = *static_cast<Buffer*>(context);
        if (count > b.remaining) return false;
        memcpy(b.data, bytes, count);
        b.data += count;
        b.remaining -= count;
        return true;
    };
    return stream(s, scratch, copy, &buffer) ? size : 0;
}
