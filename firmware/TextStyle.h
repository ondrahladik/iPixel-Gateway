#pragma once
#include "ConfigManager.h"
#include "GraphicsEngine.h"

namespace TextStyle {
size_t count(const char* text);
uint32_t color(const ScreenConfig& settings, size_t index, size_t count);
void draw(Frame& frame, const ScreenConfig& settings, int x, int y, int scale, bool bold);
}
