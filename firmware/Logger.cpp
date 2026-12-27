#include "Logger.h"
#include <cstdarg>

void Logger::add(const char* format, ...) {
    Entry event{};
    event.ms = millis();
    va_list args;
    va_start(args, format);
    vsnprintf(event.text, sizeof(event.text), format, args);
    va_end(args);
    portENTER_CRITICAL(&guard);
    entries[cursor] = event;
    cursor = (cursor + 1) % Capacity;
    if (used < Capacity) ++used;
    portEXIT_CRITICAL(&guard);
}

void Logger::exportTo(JsonArray output) {
    size_t start, count;
    portENTER_CRITICAL(&guard);
    count = used;
    start = (cursor + Capacity - used) % Capacity;
    portEXIT_CRITICAL(&guard);
    for (size_t i = 0; i < count; ++i) {
        Entry event{};
        portENTER_CRITICAL(&guard);
        event = entries[(start + i) % Capacity];
        portEXIT_CRITICAL(&guard);
        auto object = output.add<JsonObject>();
        object["ms"] = event.ms;
        object["message"] = String(event.text);
    }
}
