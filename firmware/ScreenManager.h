#pragma once
#include "ConfigManager.h"
#include "ClockScreen.h"
#include "TimeScreen.h"
#include "TextScreen.h"
#include "WeatherScreen.h"
#include "CompositeScreen.h"
#include "PlaylistManager.h"
#include "NotificationData.h"

class ScreenManager {
public:
    void activate(const Config& cfg, uint32_t id, uint32_t now, Transition effect = Transition::None);
    bool startPlaylist(const Config& cfg, uint32_t now);
    void stopPlaylist(const Config& cfg, uint32_t now);
    void cancelPlaylist() { playlist.stop(); beforePlaylist = 0; }
    void weatherFallback(const ScreenConfig* clock, bool off, uint32_t now);
    static bool scheduledOff(const Config& cfg, const std::tm* time);
    void setScheduledOff(bool off, uint32_t now);
    bool isScheduledOff() const { return scheduledOffMode; }
    void notify(const NotificationMessage& message, uint32_t now);
    void nativeConfirmed(bool confirmed, bool ready, uint32_t now);
    void nativeRejected();
    bool fallbackOff() const { return fallbackOffMode && !blank && !notificationActive; }
    void clear(uint32_t now) { blank = true; notificationActive = false; syncPause(now); due = true; effect = Transition::None; }
    bool tick(const Config& cfg, uint32_t now, const std::tm* time);
    bool scrolling() const { return !blank && (notificationActive ? noticeText.isScrolling() :
        (screen == &text && text.isScrolling()) || (screen == &composite && composite.isScrolling())); }
    bool animating() const { return effect != Transition::None; }
    bool showingComposite() const { return !blank && !notificationActive && !fallbackClock && !fallbackOffMode && screen == &composite; }
    uint32_t compositeSpeed() const { return composite.effectiveSpeed(); }
    uint8_t compositeLevel() const { return composite.level(); }
    const ScreenConfig* nativeText() const {
        if (nativePassFallback && !notificationActive) return nullptr;
        // Some panels ignore the native text background. RGB rendering preserves it.
        const ScreenConfig* text = notificationActive ? &notice.screen : selected;
        return (notificationActive || (!fallbackClock && !fallbackOffMode)) && scrolling() && !animating() &&
               text && text->nativeScroll && text->background == 0 && text->pauseMs == 0 ? text : nullptr;
    }
    uint32_t active() const { return id; }
    const Frame& frame() const { return current; }
    void setWeather(const WeatherReading& reading, const char* station) {
        weather.setReading(reading, station);
        composite.setReading(reading, station);
    }
    void setTransport(uint32_t ms, bool ready, bool inFlight, bool pending) {
        composite.setTransport(ms, ready, inFlight, pending);
        transportReady = ready && !inFlight && !pending;
    }
    PlaylistManager playlist;
    TimeControls timers;
private:
    uint32_t beforePlaylist = 0;
    const ScreenConfig* fallbackClock = nullptr;
    NotificationMessage notice;
    TextScreen noticeText;
    uint32_t noticeStarted = 0, pauseStarted = 0;
    bool notificationActive = false, paused = false, noticePriorBlank = false, nativePassReady = false;
    void syncPause(uint32_t now);
    bool fallbackOffMode = false, scheduledOffMode = false;
    uint32_t scheduledOffStart = 0, screenStarted = 0;
    ClockScreen clock;
    TimeScreen timeScreen{timers};
    TextScreen text;
    WeatherScreen weather;
    CompositeScreen composite;
    Screen* screen = nullptr;
    const ScreenConfig* selected = nullptr;
    Frame current, candidate, outgoing;
    Transition effect = Transition::None;
    uint32_t transitionStart = 0;
    uint16_t transitionMs = 0;
    bool transportReady = false, passStarted = false, passAwaiting = false, nativePassFallback = false;
    uint32_t passAckAt = 0;
    bool stepSinglePass(TextScreen& target, uint32_t now);
    bool stepTransition(uint32_t now);
    void advancePlaylist(const Config& cfg, uint32_t now, const std::tm* time);
    uint32_t id = 0, last = 0;
    bool blank = false, due = true;
};
