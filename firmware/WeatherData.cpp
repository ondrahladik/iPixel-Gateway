#include "WeatherData.h"
#include <cmath>

bool WeatherData::parse(JsonObjectConst object, WeatherReading& result) {
    if (object.isNull()) return false;
    WeatherReading next;
    const char* keys[] = {"temperature", "humidity", "pressure"};
    float* values[] = {&next.temperature, &next.humidity, &next.pressure};
    for (size_t i = 0; i < 3; ++i) {
        const auto value = object[keys[i]];
        if (value.isNull()) continue;
        if (!value.is<float>()) return false;
        const float n = value.as<float>();
        if (!std::isfinite(n) || (i == 0 && (n < -100 || n > 80)) ||
            (i == 1 && (n < 0 || n > 100)) || (i == 2 && (n < 100 || n > 1200))) return false;
        *values[i] = n;
        next.present[i] = true;
    }
    if (!next.present[0] && !next.present[1] && !next.present[2]) return false;
    result = next;
    return true;
}
