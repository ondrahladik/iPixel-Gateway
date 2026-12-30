#pragma once
#include "Screen.h"

class TextScreen final : public Screen {
public:
    const char* type() const override { return "text"; }
    void begin(const ScreenConfig& settings, uint32_t now) override;
    void update(uint32_t now, const std::tm*) override;
    void render(Frame& frame) const override;
    uint32_t intervalMs() const override;
    bool isScrolling() const;
    void stepSinglePass();
    void restartSinglePass();
    void shiftTime(uint32_t duration) { last += duration; }
    uint8_t scrollSpeed() const;
    uint32_t completedPasses() const { return passesCompleted; }
private:
    const ScreenConfig* config = nullptr;
    uint32_t last = 0, passesCompleted = 0;
    uint64_t phase = 0;
    int x = 0, scale = 1, period = 0, textWidth = 0;
    bool scrolling = false, bold = false;
};
