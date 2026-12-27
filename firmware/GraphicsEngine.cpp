#include "GraphicsEngine.h"

void Frame::clear(uint32_t color) {
    for (size_t i = 0; i < bytes; i += 3) {
        rgb[i] = color >> 16;
        rgb[i + 1] = color >> 8;
        rgb[i + 2] = color;
    }
}

void Frame::pixel(int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    const size_t i = (y * width + x) * 3;
    rgb[i] = color >> 16;
    rgb[i + 1] = color >> 8;
    rgb[i + 2] = color;
}

void Frame::rect(int x, int y, int w, int h, uint32_t color) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) pixel(x + i, y + j, color);
}
