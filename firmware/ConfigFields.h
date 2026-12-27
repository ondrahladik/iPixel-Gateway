#pragma once
#include <ArduinoJson.h>
#include <cstring>

namespace ConfigFields {
inline bool bounded(JsonVariantConst value, unsigned min, unsigned max) {
    return value.is<unsigned>() && value.as<unsigned>() >= min && value.as<unsigned>() <= max;
}

template <size_t N>
bool readString(JsonVariantConst value, char (&dest)[N], bool empty = false) {
    if (!value.is<const char*>()) return false;
    const auto text = value.as<JsonString>();
    if ((!empty && !text.size()) || text.size() >= N || strlen(text.c_str()) != text.size()) return false;
    for (size_t i = 0; i < text.size(); ++i)
        if (static_cast<uint8_t>(text.c_str()[i]) < 32) return false;
    memcpy(dest, text.c_str(), text.size() + 1);
    return true;
}

inline bool getBool(JsonObjectConst o, const char* key, bool& value) {
    if (!o[key].is<bool>()) return false;
    value = o[key].as<bool>();
    return true;
}

}
