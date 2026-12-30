#pragma once
#include "GraphicsEngine.h"

struct ScreenConfig;
namespace NativeText {
// A single iPixel text window, below the 12 KiB application limit.
using Sink = bool (*)(void*, const uint8_t*, size_t);
bool stream(const ScreenConfig& settings, Frame& scratch, Sink sink, void* context);
size_t capacity(const ScreenConfig& settings);
size_t encode(const ScreenConfig& settings, Frame& scratch, uint8_t* output, size_t capacity);
}
