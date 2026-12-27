#pragma once
#include "GraphicsEngine.h"
#include <ctime>

struct ScreenConfig;
class Screen {
public:
    virtual ~Screen() = default;
    virtual const char* type() const = 0;
    virtual void begin(const ScreenConfig& settings, uint32_t now) = 0;
    virtual void update(uint32_t now, const std::tm* time) = 0;
    virtual void render(Frame& frame) const = 0;
    virtual uint32_t intervalMs() const = 0;
};
