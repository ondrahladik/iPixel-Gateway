#include "PlaylistManager.h"
#include "ConfigManager.h"

bool PlaylistManager::startDaily(size_t count) {
    playing = count > 0;
    position = NoPosition;
    overridePosition = NoPosition;
    finished = false;
    return playing;
}

bool PlaylistManager::selectDaily(const ScheduleEntry* items, size_t count, uint16_t minute) {
    if (!playing || count == 0) return false;
    size_t selected = count - 1;
    for (size_t i = 0; i < count && items[i].minute <= minute; ++i) selected = i;
    if (selected == position) return false;
    position = selected;
    return true;
}

bool PlaylistManager::start(size_t count, uint32_t now) {
    playing = count > 0;
    position = 0;
    started = now;
    overridePosition = NoPosition;
    finished = false;
    return playing;
}

bool PlaylistManager::selectCombined(const ScheduleEntry* items, size_t count, int32_t secondOfDay, uint32_t now) {
    if (!playing) return false;
    size_t selected = NoPosition;
    uint32_t nearest = 86401;
    if (secondOfDay >= 0 && secondOfDay < 86400) {
        for (size_t i = 0; i < count; ++i) {
            const uint32_t elapsed = (uint32_t(secondOfDay) + 86400 - uint32_t(items[i].minute) * 60) % 86400;
            if (elapsed < items[i].seconds && elapsed < nearest) {
                selected = i;
                nearest = elapsed;
            }
        }
    }
    if (selected == overridePosition) return false;
    if (overridePosition == NoPosition) pausedAt = now;
    if (selected == NoPosition) started += now - pausedAt;
    overridePosition = selected;
    return true;
}

bool PlaylistManager::advance(size_t count, bool repeat, uint16_t seconds, uint32_t now, bool holdAtEnd) {
    if (!playing || finished || overridePosition != NoPosition || now - started < uint32_t(seconds) * 1000) return false;
    if (position + 1 >= count && !repeat) {
        if (holdAtEnd) finished = true;
        else stop();
        return false;
    }
    position = position + 1 < count ? position + 1 : 0;
    started = now;
    return true;
}
