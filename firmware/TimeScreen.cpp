#include "TimeScreen.h"
#include "ClockScreen.h"
#include "TimerDate.h"
#include <algorithm>

TimeControls::State& TimeControls::get(const ScreenConfig& config, uint32_t now) {
    State* free = nullptr;
    for (auto& state : states) {
        if (state.id == config.id) {
            const uint32_t limit = config.timer ? config.timerSeconds * 1000 : 359999000;
            if (state.timer != config.timer || state.fixed != (config.timer && config.timerFixed) || state.limitMs != limit)
                state = {config.id, now, 0, limit, false, config.timer, config.timer && config.timerFixed};
            return state;
        }
        if (!state.id && !free) free = &state;
    }
    // Screen IDs are unique. Reuse an unused slot after a screen is deleted.
    if (!free) {
        for (auto& state : states) if (!state.running) { free = &state; break; }
    }
    if (!free) free = &states[0];
    *free = {config.id, now, 0, config.timer ? config.timerSeconds * 1000 : 359999000, false, config.timer, config.timer && config.timerFixed};
    return *free;
}

void TimeControls::retain(const Config& cfg) {
    for (auto& state : states) {
        if (!state.id) continue;
        const int index = cfg.index(state.id);
        if (index < 0 || (!cfg.screens[index].timer && !cfg.screens[index].stopwatch)) state = {};
    }
}

void TimeControls::tick(uint32_t now) {
    for (auto& state : states) {
        if (!state.id || !state.running) continue;
        const uint32_t delta = now - state.last;
        state.last = now;
        state.elapsedMs += std::min(delta, state.limitMs - state.elapsedMs);
        if (state.elapsedMs == state.limitMs) state.running = false;
    }
}

void TimeControls::control(const ScreenConfig& config, Action action, uint32_t now) {
    tick(now);
    auto& state = get(config, now);
    if (action == Action::Reset) { state.elapsedMs = 0; state.running = false; }
    else if (action == Action::Pause) state.running = false;
    else if (state.elapsedMs < state.limitMs) { state.running = true; state.last = now; }
}

void TimeScreen::begin(const ScreenConfig& settings, uint32_t now) {
    config = &settings;
    controls.get(settings, now);
}

void TimeScreen::update(uint32_t now, const std::tm* time) {
    if (!config) return;
    valid = true;
    uint32_t seconds = 0;
    if (config->timer && config->timerFixed) {
        if (!time) { valid = false; return; }
        const uint32_t targetSecond = uint32_t(config->timerMinute) * 60 + config->timerSecond;
        if (*config->timerDate) {
            std::tm target{}, current = *time;
            if (!parseTimerDate(config->timerDate, target)) { valid = false; return; }
            target.tm_hour = config->timerMinute / 60;
            target.tm_min = config->timerMinute % 60;
            target.tm_sec = config->timerSecond;
            const auto targetTime = std::mktime(&target);
            const auto currentTime = std::mktime(&current);
            const double remaining = std::difftime(targetTime, currentTime);
            seconds = remaining <= 0 ? 0 : remaining >= 359999 ? 359999 : static_cast<uint32_t>(remaining);
        } else {
            const uint32_t currentSecond = time->tm_hour * 3600 + time->tm_min * 60 + time->tm_sec;
            seconds = (targetSecond + 86400 - currentSecond) % 86400;
        }
    } else {
        const auto& state = controls.get(*config, now);
        seconds = config->timer ? (state.limitMs - state.elapsedMs + 999) / 1000 : state.elapsedMs / 1000;
    }
    value.tm_hour = seconds / 3600;
    value.tm_min = seconds / 60 % 60;
    value.tm_sec = seconds % 60;
}

void TimeScreen::render(Frame& frame) const { ClockScreen::draw(frame, valid ? &value : nullptr, *config); }
