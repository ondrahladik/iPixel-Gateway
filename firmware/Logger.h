#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

class Logger {
public:
    void add(const char* format, ...);
    void exportTo(JsonArray output);
private:
    struct Entry { uint32_t ms; char text[112]; };
    static constexpr size_t Capacity = 48;
    Entry entries[Capacity]{};
    size_t cursor = 0, used = 0;
    portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;
};
