#pragma once
#include "WeatherData.h"
#include "WeatherPolicy.h"
#include <Arduino.h>

class WeatherClient {
public:
    struct Status {
        WeatherReading reading;
        bool busy = false, fresh = false;
        uint32_t ageMs = 0;
        int httpCode = 0;
        int networkError = 0;
        uint32_t heapBefore = 0, largestBlock = 0, stackFree = 0;
        const char* source = "none";
        char station[33]{};
    };
    void poll(const char* station, bool online, uint32_t now);
    Status status(uint32_t now);
    static uint32_t requiredHeap();
private:
    static void run(void* self);
    void fetch();
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    Status state;
    char runningStation[33]{};
    uint32_t lastAttempt = 0, lastSuccess = 0, retryMs = WeatherPolicy::InitialRetry;
    bool attempted = false, success = false, failed = false;
    uint32_t revision = 0;
};
