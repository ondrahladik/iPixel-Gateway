#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

struct Frame {
    static constexpr int width = 96, height = 16;
    static constexpr size_t bytes = width * height * 3;
    std::array<uint8_t, bytes> rgb{};
    void clear(uint32_t color);
    void pixel(int x, int y, uint32_t color);
    void rect(int x, int y, int w, int h, uint32_t color);
    bool operator==(const Frame& other) const { return rgb == other.rgb; }
};
