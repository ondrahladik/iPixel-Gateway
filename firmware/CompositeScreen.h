#pragma once
#include "Screen.h"
#include "WeatherData.h"

class CompositeScreen final : public Screen {
public:
    const char* type() const override { return "composite"; }
    void begin(const ScreenConfig& settings, uint32_t now) override;
    void update(uint32_t now, const std::tm* time) override;
    void render(Frame& frame) const override;
    uint32_t intervalMs() const override { return interval; }
    void setReading(const WeatherReading& value, const char* station);
    void setTransport(uint32_t ms, bool ready, bool inFlight, bool pending);
    bool busy() const { return connected && (transferring || (started && pending)); }
    bool isScrolling() const { return scrolling; }
    uint32_t effectiveSpeed() const;
    uint8_t level() const;
    void shiftTime(uint32_t duration) { last += duration; pauseStarted += duration; }
private:
    const ScreenConfig* config = nullptr;
    WeatherReading reading{};
    char source[33]{}, clockText[6] = "--:--", weatherText[3][16]{};
    uint32_t last = 0, interval = 300;
    uint32_t pauseStarted = 0;
    int period = Frame::width, x = 0;
    bool scrolling = false, connected = false, transferring = false, pending = false;
    bool started = false, pausing = false;
};
