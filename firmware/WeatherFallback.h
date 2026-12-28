#pragma once
#include "ConfigManager.h"

// Tracks the last valid response separately for each configured weather screen.
class WeatherFallback {
public:
    static constexpr uint32_t Timeout = 60UL * 60UL * 1000UL;
    struct Decision { const ScreenConfig* clock = nullptr; bool off = false; };
    Decision select(const Config& cfg, uint32_t active, const char* station,
                    bool hasReading, uint32_t age, uint32_t now);
private:
    struct Record {
        uint32_t id = 0, lastGood = 0;
        char station[33]{};
        bool expired = false;
    };
    Record records[MaxScreens]{};
};
