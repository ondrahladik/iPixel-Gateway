#pragma once
#include "Screen.h"
#include "ConfigManager.h"

// Runtime state stays in RAM and survives switching between screens.
class TimeControls {
public:
    enum class Action { Start, Pause, Reset };
    struct State { uint32_t id = 0, last = 0, elapsedMs = 0, limitMs = 0; bool running = false, timer = false, fixed = false; };
    State& get(const ScreenConfig& config, uint32_t now);
    void tick(uint32_t now);
    void retain(const Config& cfg);
    void control(const ScreenConfig& config, Action action, uint32_t now);
private:
    State states[MaxScreens]{};
};

class TimeScreen final : public Screen {
public:
    explicit TimeScreen(TimeControls& controls) : controls(controls) {}
    const char* type() const override { return "time"; }
    void begin(const ScreenConfig& settings, uint32_t now) override;
    void update(uint32_t now, const std::tm* time) override;
    void render(Frame& frame) const override;
    uint32_t intervalMs() const override { return 100; }
private:
    TimeControls& controls;
    const ScreenConfig* config = nullptr;
    std::tm value{};
    bool valid = true;
};
