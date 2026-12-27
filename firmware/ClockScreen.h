#pragma once
#include "Screen.h"

class ClockScreen final : public Screen {
public:
    const char* type() const override { return "clock"; }
    void begin(const ScreenConfig& settings, uint32_t now) override;
    void update(uint32_t now, const std::tm* time) override;
    void render(Frame& frame) const override;
    uint32_t intervalMs() const override { return 100; }
    static void draw(Frame& frame, const std::tm* time, const ScreenConfig& settings);
private:
    const ScreenConfig* config = nullptr;
    std::tm local{};
    bool valid = false;
};
