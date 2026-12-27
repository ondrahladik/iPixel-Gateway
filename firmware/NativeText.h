#pragma once
#include "GraphicsEngine.h"

struct ScreenConfig;
namespace NativeText {
// A single iPixel text window, below the 12 KiB application limit.
size_t capacity(const ScreenConfig& settings);
size_t encode(const ScreenConfig& settings, Frame& scratch, uint8_t* output, size_t capacity);
}
