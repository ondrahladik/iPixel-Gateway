#include "WeatherFallback.h"
#include <cstring>

WeatherFallback::Decision WeatherFallback::select(const Config& cfg, uint32_t active,
        const char* station, bool hasReading, uint32_t age, uint32_t now) {
    const int index = cfg.index(active);
    if (index < 0 || !cfg.screens[index].weather) return {};
    const auto& screen = cfg.screens[index];
    auto& record = records[index];
    if (record.id != screen.id || strcmp(record.station, screen.station)) {
        record = {};
        record.id = screen.id;
        strncpy(record.station, screen.station, sizeof(record.station) - 1);
        record.lastGood = now;
    }
    if (hasReading && station && !strcmp(station, screen.station) && age < Timeout) {
        record.lastGood = now - age;
        record.expired = false;
    }
    if (now - record.lastGood >= Timeout) record.expired = true;
    if (!record.expired) return {};
    for (size_t i = 0; i < cfg.screenCount; ++i)
        if (cfg.screens[i].clock && !cfg.screens[i].weather) return {&cfg.screens[i], false};
    return {nullptr, true};
}
