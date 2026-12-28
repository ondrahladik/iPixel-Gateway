#pragma once
#include "ConfigManager.h"
#include "ClockScreen.h"
#include "TextScreen.h"
#include "WeatherScreen.h"
#include "PlaylistManager.h"

class ScreenManager {
public:
    void activate(const Config& cfg, uint32_t id, uint32_t now, Transition effect = Transition::None);
    void weatherFallback(const ScreenConfig* clock, bool off, uint32_t now);
    bool fallbackOff() const { return fallbackOffMode && !blank; }
    void clear() { blank = true; due = true; effect = Transition::None; }
    bool tick(const Config& cfg, uint32_t now, const std::tm* time);
    bool scrolling() const { return !blank && screen == &text && text.isScrolling(); }
    bool animating() const { return effect != Transition::None; }
    const ScreenConfig* nativeText() const {
        // Some panels ignore the native text background. RGB rendering preserves it.
        return scrolling() && !animating() && selected && selected->nativeScroll &&
               selected->background == 0 && selected->pauseMs == 0 ? selected : nullptr;
    }
    uint32_t active() const { return id; }
    const Frame& frame() const { return current; }
    void setWeather(const WeatherReading& reading, const char* station) { weather.setReading(reading, station); }
    PlaylistManager playlist;
private:
    const ScreenConfig* fallbackClock = nullptr;
    uint32_t fallbackStarted = 0;
    bool fallbackOffMode = false;
    ClockScreen clock;
    TextScreen text;
    WeatherScreen weather;
    Screen* screen = nullptr;
    const ScreenConfig* selected = nullptr;
    Frame current, candidate, outgoing;
    Transition effect = Transition::None;
    uint32_t transitionStart = 0;
    uint16_t transitionMs = 0;
    bool stepTransition(uint32_t now);
    void advancePlaylist(const Config& cfg, uint32_t now, const std::tm* time);
    uint32_t id = 0, last = 0;
    bool blank = false, due = true;
};
