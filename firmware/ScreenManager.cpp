#include "ScreenManager.h"
#include <algorithm>

void ScreenManager::activate(const Config& cfg, uint32_t requested, uint32_t now, Transition transition) {
    const int index = cfg.index(requested);
    if (index < 0) return;
    const auto& item = cfg.screens[index];
    // Native text owns the panel animation; intermediate RGB frames cannot track its position.
    if (nativeText() || item.nativeScroll) transition = Transition::None;
    if (screen && !blank && id != requested && transition != Transition::None) {
        outgoing = current;
        effect = transition;
        transitionStart = now;
        transitionMs = cfg.transitionMs;
    } else effect = Transition::None;
    fallbackClock = nullptr;
    fallbackOffMode = false;
    notificationActive = false;
    syncPause(now);
    selected = &item;
    id = item.id;
    screen = item.composite ? static_cast<Screen*>(&composite) :
             item.weather ? static_cast<Screen*>(&weather) :
             item.clock ? static_cast<Screen*>(&clock) : static_cast<Screen*>(&text);
    screen->begin(item, now);
    blank = false;
    due = true;
}

void ScreenManager::weatherFallback(const ScreenConfig* clock, bool off, uint32_t now) {
    if (fallbackClock == clock && fallbackOffMode == off) return;

    fallbackClock = clock;
    fallbackOffMode = off;
    syncPause(now);
    effect = Transition::None;
    due = true;
}

void ScreenManager::syncPause(uint32_t now) {
    const bool hold = notificationActive || fallbackClock || fallbackOffMode;
    if (!paused && hold) pauseStarted = now;
    if (paused && !hold && playlist.running()) playlist.shiftTime(now - pauseStarted);
    paused = hold;
}

void ScreenManager::notify(const NotificationMessage& message, uint32_t now) {
    if (!notificationActive) noticePriorBlank = blank;
    notice = message;
    noticeText.begin(notice.screen, now);
    noticeStarted = now;
    nativePassReady = false;
    notificationActive = true;
    syncPause(now);
    effect = Transition::None;
    blank = false;
    due = true;
}

void ScreenManager::nativeConfirmed(bool confirmed, bool ready, uint32_t now) {
    if (!notificationActive || !notice.endOnPasses || !nativeText() || nativePassReady) return;
    if (confirmed) {
        nativePassReady = true;
        noticeStarted = now;
        noticeText.begin(notice.screen, now);
        due = true;
    } else if (!ready) {
        // A disconnected or busy panel has not yet had a chance to accept this command.
        noticeStarted = now;
    } else if (now - noticeStarted >= 10000) {
        // If native text was not accepted, return to the RGB path.
        notice.screen.nativeScroll = false;
        noticeText.begin(notice.screen, now);
        due = true;
    }
}

void ScreenManager::advancePlaylist(const Config& cfg, uint32_t now, const std::tm* time) {
    if (!playlist.running()) return;
    if (cfg.playlistMode == PlaylistMode::Combined) {
        const int32_t second = time ? time->tm_hour * 3600 + time->tm_min * 60 + time->tm_sec : -1;
        if (playlist.selectCombined(cfg.schedule, cfg.scheduleCount, second, now)) {
            const size_t index = playlist.overrideIndex();
            const uint32_t next = index == PlaylistManager::NoPosition ?
                cfg.entries[playlist.index()].id : cfg.schedule[index].id;
            if (next != id || blank) activate(cfg, next, now, cfg.transition);
        }
        if (playlist.overrideIndex() != PlaylistManager::NoPosition) return;
        if (playlist.advance(cfg.entryCount, cfg.repeat, cfg.entries[playlist.index()].seconds, now, true))
            activate(cfg, cfg.entries[playlist.index()].id, now, cfg.transition);
        return;
    }
    if (cfg.playlistMode == PlaylistMode::Daily) {
        if (!time || !playlist.selectDaily(cfg.schedule, cfg.scheduleCount, time->tm_hour * 60 + time->tm_min))
            return;
        const auto next = cfg.schedule[playlist.index()].id;
        if (next != id || blank) activate(cfg, next, now, cfg.transition);
    } else if (playlist.advance(cfg.entryCount, cfg.repeat, cfg.entries[playlist.index()].seconds, now)) {
        activate(cfg, cfg.entries[playlist.index()].id, now, cfg.transition);
    }
}

bool ScreenManager::stepTransition(uint32_t now) {
    const auto elapsed = now - transitionStart;
    if (elapsed >= transitionMs) {
        current = candidate;
        effect = Transition::None;
        last = now;
        return true;
    }
    if (now - last < 60) return false;
    last = now;
    if (effect == Transition::Fade) {
        for (size_t i = 0; i < Frame::bytes; ++i)
            current.rgb[i] = (outgoing.rgb[i] * (transitionMs - elapsed) + candidate.rgb[i] * elapsed) / transitionMs;
    } else {
        const int offset = Frame::width * elapsed / transitionMs;
        for (int y = 0; y < Frame::height; ++y) {
            for (int x = 0; x < Frame::width; ++x) {
                const int shifted = effect == Transition::Slide ? x + offset : x;
                const bool incoming = effect == Transition::Slide ? shifted >= Frame::width : x < offset;
                const int sourceX = incoming && effect == Transition::Slide ? shifted - Frame::width : shifted;
                const auto& source = incoming ? candidate : outgoing;
                const size_t src = (y * Frame::width + sourceX) * 3;
                const size_t dst = (y * Frame::width + x) * 3;
                std::copy_n(source.rgb.begin() + src, 3, current.rgb.begin() + dst);
            }
        }
    }
    return true;
}

bool ScreenManager::tick(const Config& cfg, uint32_t now, const std::tm* time) {
    const bool waitNative = notificationActive && notice.endOnPasses && nativeText() && !nativePassReady;
    if (notificationActive && notice.endOnPasses && !waitNative) noticeText.update(now, time);
    const bool countPasses = notificationActive && notice.endOnPasses && noticeText.isScrolling();
    if (notificationActive && !waitNative &&
        (countPasses ? noticeText.completedPasses() >= notice.passes :
                       now - noticeStarted >= notice.durationMs)) {
        notificationActive = false;
        blank = noticePriorBlank;
        syncPause(now);
        due = true;
    }
    if (notificationActive) {
        if (!due && now - last < noticeText.intervalMs()) return false;
        last = now;
        const bool forced = due;
        due = false;
        if (!waitNative) noticeText.update(now, time);
        noticeText.render(candidate);
        if (candidate == current) return forced;
        current = candidate;
        return true;
    }
    if (!fallbackClock && !fallbackOffMode) advancePlaylist(cfg, now, time);
    if (!blank && (fallbackClock || fallbackOffMode)) {
        if (!due && now - last < 100) return false;
        last = now;
        const bool forced = due;
        due = false;
        if (fallbackOffMode) candidate.clear(0);
        else ClockScreen::draw(candidate, time, *fallbackClock);
        if (candidate == current) return forced;
        current = candidate;
        return true;
    }
    if (animating()) {
        if (due) {
            screen->update(now, time);
            screen->render(candidate);
            due = false;
        }
        return stepTransition(now);
    }
    if (!screen || (screen == &composite && composite.busy()) ||
        (!due && now - last < screen->intervalMs())) return false;
    last = now;
    const bool forced = due;
    due = false;
    if (blank) candidate.clear(0);
    else {
        screen->update(now, time);
        screen->render(candidate);
    }
    if (candidate == current) return forced;
    current = candidate;
    return true;
}
