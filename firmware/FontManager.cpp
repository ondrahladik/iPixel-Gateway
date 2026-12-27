#include "FontManager.h"
#include <cstring>

namespace {
struct Glyph { char code; uint8_t rows[7]; };
constexpr Glyph glyphs[] = {
    {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}},
    {'C',{14,17,16,16,16,17,14}}, {'D',{30,17,17,17,17,17,30}},
    {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
    {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}},
    {'I',{14,4,4,4,4,4,14}}, {'J',{7,2,2,2,18,18,12}},
    {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
    {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,25,21,19,19,17}},
    {'O',{14,17,17,17,17,17,14}}, {'P',{30,17,17,30,16,16,16}},
    {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
    {'S',{15,16,16,14,1,1,30}}, {'T',{31,4,4,4,4,4,4}},
    {'U',{17,17,17,17,17,17,14}}, {'V',{17,17,17,17,17,10,4}},
    {'W',{17,17,17,21,21,27,17}}, {'X',{17,17,10,4,10,17,17}},
    {'Y',{17,17,10,4,4,4,4}}, {'Z',{31,1,2,4,8,16,31}},
    {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},
    {'2',{14,17,1,2,4,8,31}}, {'3',{30,1,1,14,1,1,30}},
    {'4',{2,6,10,18,31,2,2}}, {'5',{31,16,16,30,1,1,30}},
    {'6',{14,16,16,30,17,17,14}}, {'7',{31,1,2,4,8,8,8}},
    {'8',{14,17,17,14,17,17,14}}, {'9',{14,17,17,15,1,1,14}},
    {' ',{0,0,0,0,0,0,0}}, {'-',{0,0,0,14,0,0,0}},
    {'.',{0,0,0,0,0,0,4}}, {',',{0,0,0,0,0,4,8}},
    {':',{0,4,0,0,4,0,0}}, {'!',{4,4,4,4,4,0,4}},
    {'/',{1,1,2,4,8,16,16}}, {'+',{0,4,4,31,4,4,0}},
    {'%',{17,2,4,4,8,16,17}}, {'?',{14,17,1,2,4,0,4}}
};
constexpr Glyph lowerGlyphs[] = {
    {'a',{0,0,14,1,15,17,15}}, {'b',{16,16,30,17,17,17,30}},
    {'c',{0,0,14,16,16,17,14}}, {'d',{1,1,15,17,17,17,15}},
    {'e',{0,0,14,17,31,16,14}}, {'f',{6,9,8,28,8,8,8}},
    {'g',{0,0,15,17,15,1,14}}, {'h',{16,16,30,17,17,17,17}},
    {'i',{4,0,12,4,4,4,14}}, {'j',{2,0,6,2,2,18,12}},
    {'k',{16,16,18,20,24,20,18}}, {'l',{12,4,4,4,4,4,14}},
    {'m',{0,0,26,21,21,21,21}}, {'n',{0,0,30,17,17,17,17}},
    {'o',{0,0,14,17,17,17,14}}, {'p',{0,0,30,17,30,16,16}},
    {'q',{0,0,15,17,15,1,1}}, {'r',{0,0,22,25,16,16,16}},
    {'s',{0,0,15,16,14,1,30}}, {'t',{8,8,28,8,8,9,6}},
    {'u',{0,0,17,17,17,19,13}}, {'v',{0,0,17,17,17,10,4}},
    {'w',{0,0,17,17,21,21,10}}, {'x',{0,0,17,10,4,10,17}},
    {'y',{0,0,17,17,15,1,14}}, {'z',{0,0,31,2,4,8,31}}
};
struct Accent { uint16_t upper, lower; char base; uint8_t top, bottom; };
constexpr Accent accents[] = {
    {0xc1,0xe1,'A',4,8}, {0x10c,0x10d,'C',10,4}, {0x10e,0x10f,'D',10,4},
    {0xc9,0xe9,'E',4,8}, {0x11a,0x11b,'E',10,4}, {0xcd,0xed,'I',4,8},
    {0x147,0x148,'N',10,4}, {0xd3,0xf3,'O',4,8}, {0x158,0x159,'R',10,4},
    {0x160,0x161,'S',10,4}, {0x164,0x165,'T',10,4}, {0xda,0xfa,'U',4,8},
    {0x16e,0x16f,'U',4,10}, {0xdd,0xfd,'Y',4,8}, {0x17d,0x17e,'Z',10,4}
};

void row(Frame& frame, uint8_t bits, int x, int y, int sx, int sy, uint32_t color, bool bold) {
    for (int col = 0; col < 5; ++col)
        if (bits & (16 >> col)) frame.rect(x + col * sx, y, sx + (bold ? 1 : 0), sy, color);
}
}

uint32_t FontManager::next(const char*& utf8) {
    const uint8_t lead = static_cast<uint8_t>(*utf8);
    if (!lead) return 0;
    ++utf8;
    if (lead < 128) return lead;
    int count = lead >= 0xc2 && lead <= 0xdf ? 1 :
                lead >= 0xe0 && lead <= 0xef ? 2 :
                lead >= 0xf0 && lead <= 0xf4 ? 3 : 0;
    if (!count) return '?';
    uint32_t code = lead & (0x7f >> (count + 1));
    const uint32_t minimum = count == 1 ? 0x80 : count == 2 ? 0x800 : 0x10000;
    while (count--) {
        const uint8_t c = static_cast<uint8_t>(*utf8);
        if ((c & 0xc0) != 0x80) return '?';
        code = (code << 6) | (c & 63);
        ++utf8;
    }
    return code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff) ? '?' : code;
}

int FontManager::measure(const char* utf8, int scale, bool bold) {
    const int advance = 6 * scale + (bold ? 1 : 0);
    int width = 0;
    while (next(utf8)) width += advance;
    return width ? width - scale : 0;
}

void FontManager::draw(Frame& frame, const char* utf8, int x, int y, int scale, uint32_t color, bool bold, bool lowercase) {
    const int accentHeight = 2;
    while (uint32_t code = next(utf8)) {
        if (x >= Frame::width) break;
        if (x + 5 * scale + (bold ? 1 : 0) > 0) {
            uint8_t top = 0, bottom = 0;
            for (const auto& a : accents) {
                if (code != a.upper && code != a.lower) continue;
                code = lowercase && code == a.lower ? a.base + ('a' - 'A') : a.base;
                top = a.top;
                bottom = a.bottom;
                break;
            }
            if (!lowercase && code >= 'a' && code <= 'z') code -= 'a' - 'A';
            const Glyph* glyph = &glyphs[sizeof(glyphs) / sizeof(*glyphs) - 1];
            if (lowercase && code >= 'a' && code <= 'z') glyph = &lowerGlyphs[code - 'a'];
            for (const auto& candidate : glyphs) {
                if (static_cast<uint32_t>(candidate.code) == code) {
                    glyph = &candidate;
                    break;
                }
            }
            row(frame, top, x, y, scale, 1, color, bold);
            row(frame, bottom, x, y + 1, scale, 1, color, bold);
            for (int r = 0; r < 7; ++r)
                row(frame, glyph->rows[r], x, y + accentHeight + r * scale, scale, scale, color, bold);
        }
        x += 6 * scale + (bold ? 1 : 0);
    }
}
