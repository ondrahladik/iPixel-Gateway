#pragma once
#include <ArduinoJson.h>

// Short keys keep the NVS representation small. Public JSON keeps its full field names.
namespace ConfigStorage {
struct Field { const char* full; const char* shortName; };
inline constexpr Field fields[] = {
    {"id", "A"}, {"name", "B"}, {"type", "C"}, {"color", "D"},
    {"background", "E"}, {"station", "F"}, {"valueColors", "G"},
    {"labelColors", "H"}, {"lineColor", "I"}, {"showLines", "J"},
    {"clockColor", "K"}, {"scrollLevel", "L"}, {"blink", "M"},
    {"font", "N"}, {"colonColor", "O"}, {"timerFixed", "P"},
    {"timerMinute", "Q"}, {"timerSecond", "R"}, {"timerDate", "S"},
    {"timerSeconds", "T"}, {"timerMinutes", "U"}, {"text", "V"},
    {"scale", "W"}, {"align", "X"}, {"speed", "Y"}, {"scroll", "Z"},
    {"autoScroll", "a"}, {"nativeScroll", "b"}, {"lowercase", "c"},
    {"reverseScroll", "d"}, {"singlePass", "e"}, {"pauseMs", "f"},
    {"effectColor", "g"}, {"textEffect", "h"}
};

inline bool transform(JsonDocument& doc, bool compact) {
    if (!compact && doc["packed"] != 1) return false;
    auto screens = doc["screens"].as<JsonArray>();
    if (screens.isNull()) return false;
    for (JsonObject screen : screens) {
        for (const auto& field : fields) {
            const char* from = compact ? field.full : field.shortName;
            const char* to = compact ? field.shortName : field.full;
            if (screen[from].isNull()) continue;
            JsonVariantConst value = screen[from].as<JsonVariantConst>();
            if (!screen[to].set(value)) return false;
            screen.remove(from);
        }
    }
    if (compact) doc["packed"] = 1;
    else doc.remove("packed");
    return !doc.overflowed();
}
}
