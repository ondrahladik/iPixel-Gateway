#pragma once
#include <Arduino.h>
#include <atomic>
#include <ctime>

class TimeManager {
public:
    void begin();
    void configure(const char* tz, const char* server);
    bool local(std::tm& time) const;
    time_t lastSync() const { return last.load(); }
private:
    static std::atomic<uint32_t> last;
};
