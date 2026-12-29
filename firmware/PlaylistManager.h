#pragma once
#include <stdint.h>
#include <stddef.h>

struct ScheduleEntry;

class PlaylistManager {
public:
    static constexpr bool resumeOnBoot(bool savedPresent, bool saved, bool legacyAutostart) {
        return savedPresent ? saved : legacyAutostart;
    }
    static constexpr size_t NoPosition = static_cast<size_t>(-1);
    bool start(size_t count, uint32_t now);
    bool startDaily(size_t count);
    bool selectDaily(const ScheduleEntry* items, size_t count, uint16_t minute);
    bool selectCombined(const ScheduleEntry* items, size_t count, int32_t secondOfDay, uint32_t now);
    void stop() { playing = false; overridePosition = NoPosition; }
    bool advance(size_t count, bool repeat, uint16_t seconds, uint32_t now, bool holdAtEnd = false);
    void shiftTime(uint32_t duration) {
        started += duration;
        if (overridePosition != NoPosition) pausedAt += duration;
    }
    size_t index() const { return position; }
    size_t overrideIndex() const { return overridePosition; }
    bool running() const { return playing; }
private:
    bool playing = false;
    bool finished = false;
    size_t position = 0;
    size_t overridePosition = NoPosition;
    uint32_t started = 0, pausedAt = 0;
};
