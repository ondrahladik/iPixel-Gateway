#pragma once
#include <Arduino.h>

class SystemManager {
public:
    static constexpr const char* version = "1.10.0";
    static uint64_t uptime();
    void schedule(uint32_t now, uint32_t wait = 1000);
    void tick(uint32_t now) const;
    bool restarting() const { return pending; }
private:
    uint32_t deadline = 0;
    bool pending = false;
};
