#pragma once
#include <ArduinoJson.h>

struct WeatherReading {
    float temperature = 0, humidity = 0, pressure = 0;
    bool present[3]{};
};

namespace WeatherData {
bool parse(JsonObjectConst object, WeatherReading& result);
}
