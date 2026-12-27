#pragma once
#include "Screen.h"
#include "WeatherData.h"

struct ScreenConfig;
class WeatherScreen : public Screen {
public:
    const char* type() const override { return "weather"; }
    void begin(const ScreenConfig& settings, uint32_t now) override;
    void update(uint32_t, const std::tm*) override {}
    void render(Frame& frame) const override;
    uint32_t intervalMs() const override { return 1000; }
    void setReading(const WeatherReading& value, const char* station);
    static void draw(Frame& frame, const ScreenConfig& config, const WeatherReading& reading);
private:
    const ScreenConfig* config = nullptr;
    WeatherReading reading;
    char source[33]{};
};
