#pragma once
#include "GraphicsEngine.h"

class FontManager {
public:
    static uint32_t next(const char*& utf8);
    static int measure(const char* utf8, int scale, bool bold = false);
    static void draw(Frame& frame, const char* utf8, int x, int y, int scale, uint32_t color, bool bold = false, bool lowercase = false);
};
