#include "ConfigManager.h"
#include "ConfigFields.h"
#include "TimerDate.h"
#include <cctype>
#include <algorithm>

using namespace ConfigFields;

namespace {
bool hostValid(const char* hostname, bool dots) {
    bool first = true;
    char previous = 0;
    for (const char* c = hostname; *c; ++c) {
        if (dots && *c == '.') {
            if (first || previous == '-') return false;
            first = true;
        } else {
            if (!(isalnum(static_cast<unsigned char>(*c)) || (*c == '-' && !first))) return false;
            first = false;
        }
        previous = *c;
    }
    return !first && previous != '-';
}

bool consume(const char*& text, char expected) {
    if (*text != expected) return false;
    ++text;
    return true;
}

bool number(const char*& text, unsigned min, unsigned max) {
    unsigned value = 0;
    const char* start = text;
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text++ - '0');
        if (value > max) return false;
    }
    return text != start && value >= min;
}

bool abbreviation(const char*& text) {
    const bool quoted = consume(text, '<');
    const char* start = text;
    while (isalpha(static_cast<unsigned char>(*text)) ||
           (quoted && (isdigit(static_cast<unsigned char>(*text)) || *text == '+' || *text == '-'))) ++text;
    return text - start >= 3 && (!quoted || consume(text, '>'));
}

bool offset(const char*& text, unsigned maxHours) {
    if (*text == '-' || *text == '+') ++text;
    if (!number(text, 0, maxHours)) return false;
    for (int i = 0; i < 2 && consume(text, ':'); ++i)
        if (!number(text, 0, 59)) return false;
    return true;
}

bool transition(const char*& text) {
    if (consume(text, 'M')) {
        if (!number(text, 1, 12) || !consume(text, '.') || !number(text, 1, 5) ||
            !consume(text, '.') || !number(text, 0, 6)) return false;
    } else if (consume(text, 'J')) {
        if (!number(text, 1, 365)) return false;
    } else if (!number(text, 0, 365)) return false;
    return !consume(text, '/') || offset(text, 167);
}

bool timezoneValid(const char* tz) {
    if (!abbreviation(tz) || !offset(tz, 24)) return false;
    if (!*tz) return true;
    if (!abbreviation(tz)) return false;
    if (*tz && *tz != ',' && !offset(tz, 24)) return false;
    return !*tz || (consume(tz, ',') && transition(tz) && consume(tz, ',') && transition(tz) && !*tz);
}

}

int Config::index(uint32_t id) const {
    for (size_t i = 0; i < screenCount; ++i)
        if (screens[i].id == id) return i;
    return -1;
}

bool ConfigManager::macValid(const char* value) {
    if (!value || strlen(value) != 17) return false;
    for (size_t i = 0; i < 17; ++i)
        if (i % 3 == 2 ? value[i] != ':' : !isxdigit(static_cast<unsigned char>(value[i]))) return false;
    return true;
}

bool ConfigManager::screenFrom(JsonObjectConst o, ScreenConfig& s) {
    const char* type = o["type"] | "";
    if (strcmp(type, "clock") && strcmp(type, "timer") && strcmp(type, "stopwatch") && strcmp(type, "text") && strcmp(type, "weather") && strcmp(type, "composite")) return false;
    s.timer = !strcmp(type, "timer");
    s.stopwatch = !strcmp(type, "stopwatch");
    s.clock = !strcmp(type, "clock");
    s.weather = !strcmp(type, "weather");
    s.composite = !strcmp(type, "composite");
    if (!readString(o["name"], s.name) || !bounded(o["color"], 0, 0xffffff) ||
        !bounded(o["background"], 0, 0xffffff)) return false;
    s.color = o["color"];
    s.background = o["background"];
    if (s.weather || s.composite) {
        if (!readString(o["station"], s.station)) return false;
        for (const char* c = s.station; *c; ++c)
            if (!isxdigit(static_cast<unsigned char>(*c))) return false;
        const auto values = o["valueColors"].as<JsonArrayConst>();
        const auto labels = o["labelColors"].as<JsonArrayConst>();
        if (values.size() != 3 || (s.weather && (labels.size() != 3 || !bounded(o["lineColor"], 0, 0xffffff)))) return false;
        for (size_t i = 0; i < 3; ++i) {
            if (!bounded(values[i], 0, 0xffffff) || (s.weather && !bounded(labels[i], 0, 0xffffff))) return false;
            s.valueColors[i] = values[i];
            if (s.weather) s.labelColors[i] = labels[i];
        }
        if (s.weather) {
            s.lineColor = o["lineColor"];
            s.showLines = true;
            if (!o["showLines"].isNull() && !getBool(o, "showLines", s.showLines)) return false;
            return true;
        }
        if (!bounded(o["clockColor"], 0, 0xffffff)) return false;
        s.clockColor = o["clockColor"];
        s.showLines = false;
        if (!o["showLines"].isNull() && !getBool(o, "showLines", s.showLines)) return false;
        if (!o["lineColor"].isNull()) {
            if (!bounded(o["lineColor"], 0, 0xffffff)) return false;
            s.lineColor = o["lineColor"];
        }
    }
    if (!o["font"].isNull() && !o["font"].is<const char*>()) return false;
    const auto font = o["font"].as<JsonString>();
    if (!font.isNull() && font.size() != strlen(font.c_str())) return false;
    const char* name = font.isNull() ? (s.timeDisplay() ? "segment" : "classic") : font.c_str();
    if (s.timeDisplay()) {
        if (!strcmp(name, "segment")) s.font = ScreenFont::Segment;
        else if (!strcmp(name, "bitmap")) s.font = ScreenFont::Bitmap;
        else return false;
        s.colonColor = ScreenConfig::InheritColor;
        if (!o["colonColor"].isNull()) {
            if (!bounded(o["colonColor"], 0, 0xffffff)) return false;
            s.colonColor = o["colonColor"];
        }
        if (s.timer) {
            if (!getBool(o, "timerFixed", s.timerFixed) || !bounded(o["timerMinute"], 0, 1439)) return false;
            s.timerMinute = o["timerMinute"];
            s.timerSecond = 0;
            if (!o["timerSecond"].isNull()) {
                if (!bounded(o["timerSecond"], 0, 59)) return false;
                s.timerSecond = o["timerSecond"];
            }
            s.timerDate[0] = 0;
            if (!o["timerDate"].isNull()) {
                std::tm date{};
                if (!readString(o["timerDate"], s.timerDate, true) ||
                    (*s.timerDate && !parseTimerDate(s.timerDate, date))) return false;
            }
            if (!o["timerSeconds"].isNull()) {
                if (!bounded(o["timerSeconds"], 1, 359999)) return false;
                s.timerSeconds = o["timerSeconds"];
            } else {
                if (!bounded(o["timerMinutes"], 1, 5999)) return false;
                s.timerSeconds = o["timerMinutes"].as<uint32_t>() * 60;
            }
        }
        return getBool(o, "blink", s.blink);
    }
    if (!strcmp(name, "classic")) s.font = ScreenFont::Classic;
    else if (!strcmp(name, "bold")) s.font = ScreenFont::Bold;
    else return false;
    if (!readString(o["text"], s.text, true) || !bounded(o["scale"], 0, 2) ||
        !bounded(o["align"], 0, 2) ||
        (!(s.composite && !o["scrollLevel"].isNull() && o["speed"].isNull()) &&
         !bounded(o["speed"], 0, 120))) return false;
    s.scale = o["scale"];
    s.align = o["align"];
    s.speed = o["speed"] | 0;
    if (!getBool(o, "scroll", s.scroll) || !getBool(o, "autoScroll", s.autoScroll) ||
        (!o["nativeScroll"].isNull() && !getBool(o, "nativeScroll", s.nativeScroll)) ||
        (!o["lowercase"].isNull() && !getBool(o, "lowercase", s.lowercase)) ||
        (!o["reverseScroll"].isNull() && !getBool(o, "reverseScroll", s.reverseScroll)) ||
        (!o["singlePass"].isNull() && !getBool(o, "singlePass", s.singlePass))) return false;
    if (o["singlePass"].isNull()) s.singlePass = false;
    if (!o["pauseMs"].isNull()) {
        if (!bounded(o["pauseMs"], 0, 5000)) return false;
        s.pauseMs = o["pauseMs"];
    }
    if (!o["effectColor"].isNull()) {
        if (!bounded(o["effectColor"], 0, 0xffffff)) return false;
        s.effectColor = o["effectColor"];
    }
    if (!o["textEffect"].isNull()) {
        const char* effect = o["textEffect"].as<const char*>();
        if (!effect) return false;
        if (!strcmp(effect, "none")) s.textEffect = TextEffect::None;
        else if (!strcmp(effect, "gradient")) s.textEffect = TextEffect::Gradient;
        else if (!strcmp(effect, "rainbow")) s.textEffect = TextEffect::Rainbow;
        else return false;
    }
    if (s.composite) {
        s.singlePass = false;
        // Older backups store speed in pixels per second.
        s.scrollLevel = s.speed == 0 ? 0 : s.speed <= 16 ? 1 : s.speed <= 40 ? 2 : 3;
        if (!o["scrollLevel"].isNull()) {
            if (!bounded(o["scrollLevel"], 0, 5)) return false;
            s.scrollLevel = o["scrollLevel"];
        }
        constexpr uint8_t speeds[] = {0, 4, 8, 16, 32, 48};
        s.speed = speeds[s.scrollLevel];
        s.nativeScroll = false;
        s.scale = 1;
    }
    else if (s.nativeScroll) s.background = 0;
    return true;
}

void ConfigManager::screenTo(JsonObject o, const ScreenConfig& s) {
    o["id"] = s.id;
    o["name"] = s.name;
    o["type"] = s.composite ? "composite" : s.weather ? "weather" : s.timer ? "timer" : s.stopwatch ? "stopwatch" : s.clock ? "clock" : "text";
    o["color"] = s.color;
    o["background"] = s.background;
    if (s.weather || s.composite) {
        o["station"] = s.station;
        auto values = o["valueColors"].to<JsonArray>();
        for (size_t i = 0; i < 3; ++i) values.add(s.valueColors[i]);
        if (s.weather) {
            auto labels = o["labelColors"].to<JsonArray>();
            for (size_t i = 0; i < 3; ++i) labels.add(s.labelColors[i]);
            o["lineColor"] = s.lineColor;
            o["showLines"] = s.showLines;
            return;
        }
        o["clockColor"] = s.clockColor;
        o["scrollLevel"] = s.scrollLevel;
        o["showLines"] = s.showLines;
        o["lineColor"] = s.lineColor;
    }
    o["blink"] = s.blink;
    if (s.timeDisplay()) {
        o["font"] = s.font == ScreenFont::Bitmap ? "bitmap" : "segment";
        if (s.colonColor == ScreenConfig::InheritColor) o["colonColor"] = nullptr;
        else o["colonColor"] = s.colonColor;
        if (s.timer) {
            o["timerFixed"] = s.timerFixed;
            o["timerMinute"] = s.timerMinute;
            o["timerSecond"] = s.timerSecond;
            o["timerDate"] = s.timerDate;
            o["timerSeconds"] = s.timerSeconds;
            o["timerMinutes"] = std::max<uint32_t>(1, s.timerSeconds / 60);
        }
        if (!s.clock) return;
    } else o["font"] = s.font == ScreenFont::Bold ? "bold" : "classic";
    o["text"] = s.text;
    o["scale"] = s.scale;
    o["align"] = s.align;
    o["speed"] = s.speed;
    o["scroll"] = s.scroll;
    o["autoScroll"] = s.autoScroll;
    o["nativeScroll"] = s.nativeScroll;
    o["lowercase"] = s.lowercase;
    o["reverseScroll"] = s.reverseScroll;
    o["singlePass"] = s.singlePass;
    o["pauseMs"] = s.pauseMs;
    o["effectColor"] = s.effectColor;
    o["textEffect"] = s.textEffect == TextEffect::Gradient ? "gradient" :
                      s.textEffect == TextEffect::Rainbow ? "rainbow" : "none";
}

bool ConfigManager::playlistFrom(JsonObjectConst o, Config& cfg) {
    auto entries = o["entries"].as<JsonArrayConst>();
    if (entries.isNull() || entries.size() > MaxEntries || !getBool(o, "repeat", cfg.repeat)) return false;
    const auto mode = o["mode"];
    const auto effect = o["transition"];
    if ((!mode.isNull() && !mode.is<const char*>()) || (!effect.isNull() && !effect.is<const char*>())) return false;
    const auto modeName = mode.as<JsonString>();
    const auto effectName = effect.as<JsonString>();
    if ((!modeName.isNull() && strlen(modeName.c_str()) != modeName.size()) ||
        (!effectName.isNull() && strlen(effectName.c_str()) != effectName.size())) return false;

    if (mode == "daily") cfg.playlistMode = PlaylistMode::Daily;
    else if (mode == "interval") cfg.playlistMode = PlaylistMode::Interval;
    else if (mode == "combined") cfg.playlistMode = PlaylistMode::Combined;
    else if (!mode.isNull()) return false;
    if (!o["scheduleAutostart"].isNull() && !getBool(o, "scheduleAutostart", cfg.scheduleAutostart)) return false;

    if (effect == "fade") cfg.transition = Transition::Fade;
    else if (effect == "slide") cfg.transition = Transition::Slide;
    else if (effect == "wipe") cfg.transition = Transition::Wipe;
    else if (effect == "none") cfg.transition = Transition::None;
    else if (!effect.isNull()) return false;
    if (!o["transitionMs"].isNull() && !bounded(o["transitionMs"], 200, 2000)) return false;
    cfg.transitionMs = o["transitionMs"] | cfg.transitionMs;

    if (!o["schedule"].isNull()) {
        cfg.scheduleCount = 0;
        auto schedule = o["schedule"].as<JsonArrayConst>();
        if (schedule.isNull() || schedule.size() > MaxEntries) return false;
        for (JsonObjectConst item : schedule) {
            if (!bounded(item["id"], 1, UINT32_MAX - 1) || cfg.index(item["id"].as<uint32_t>()) < 0 ||
                !bounded(item["minute"], 0, 1439)) return false;
            uint32_t seconds = cfg.playlistMode == PlaylistMode::Daily ? 0 : 60;
            if (!item["endSecond"].isNull()) {
                if (!bounded(item["endSecond"], 0, 86399)) return false;
                // Round legacy second-based endpoints up to a whole minute.
                const uint32_t end = ((item["endSecond"].as<uint32_t>() + 59) / 60) % 1440;
                seconds = ((end + 1440 - item["minute"].as<uint32_t>()) % 1440) * 60;
                if (!seconds) seconds = 86400;
            } else if (!item["endMinute"].isNull()) {
                if (!bounded(item["endMinute"], 0, 1439)) return false;
                const uint32_t start = item["minute"].as<uint32_t>();
                const uint32_t end = item["endMinute"].as<uint32_t>();
                seconds = ((end + 1440 - start) % 1440) * 60;
                if (!seconds) seconds = 86400;
            } else if (!item["seconds"].isNull()) {
                if (!bounded(item["seconds"], 1, 86400)) return false;
                if (cfg.playlistMode != PlaylistMode::Daily) seconds = ((item["seconds"].as<uint32_t>() + 59) / 60) * 60;
            }
            cfg.schedule[cfg.scheduleCount++] = {item["id"].as<uint32_t>(), item["minute"].as<uint16_t>(), seconds};
        }
        std::sort(cfg.schedule, cfg.schedule + cfg.scheduleCount,
                  [](const ScheduleEntry& a, const ScheduleEntry& b) { return a.minute < b.minute; });
        for (size_t i = 1; i < cfg.scheduleCount; ++i)
            if (cfg.schedule[i - 1].minute == cfg.schedule[i].minute) return false;
        // Older daily schedules ran until the next start, including across midnight.
        if (cfg.playlistMode == PlaylistMode::Daily) {
            for (size_t i = 0; i < cfg.scheduleCount; ++i) {
                if (cfg.schedule[i].seconds) continue;
                const auto next = cfg.schedule[(i + 1) % cfg.scheduleCount].minute;
                const auto start = cfg.schedule[i].minute;
                const uint32_t minutes = (next + 1440 - start) % 1440;
                cfg.schedule[i].seconds = (minutes ? minutes : 1440) * 60;
            }
        }
    }

    cfg.entryCount = 0;
    for (JsonObjectConst item : entries) {
        if (!bounded(item["id"], 1, UINT32_MAX - 1) || cfg.index(item["id"].as<uint32_t>()) < 0 ||
            !bounded(item["seconds"], 1, 3600)) return false;
        cfg.entries[cfg.entryCount++] = {item["id"].as<uint32_t>(), item["seconds"].as<uint16_t>()};
    }
    return true;
}

void ConfigManager::playlistTo(JsonObject o, const Config& cfg) {
    o["repeat"] = cfg.repeat;
    o["scheduleAutostart"] = cfg.scheduleAutostart;
    o["mode"] = cfg.playlistMode == PlaylistMode::Daily ? "daily" :
                cfg.playlistMode == PlaylistMode::Combined ? "combined" : "interval";
    constexpr const char* transitions[] = {"none", "fade", "slide", "wipe"};
    o["transition"] = transitions[static_cast<uint8_t>(cfg.transition)];
    o["transitionMs"] = cfg.transitionMs;
    auto schedule = o["schedule"].to<JsonArray>();
    for (size_t i = 0; i < cfg.scheduleCount; ++i) {
        auto item = schedule.add<JsonObject>();
        item["id"] = cfg.schedule[i].id;
        item["minute"] = cfg.schedule[i].minute;
        item["endMinute"] = (cfg.schedule[i].minute + (cfg.schedule[i].seconds + 59) / 60) % 1440;
    }
    auto entries = o["entries"].to<JsonArray>();
    for (size_t i = 0; i < cfg.entryCount; ++i) {
        auto item = entries.add<JsonObject>();
        item["id"] = cfg.entries[i].id;
        item["seconds"] = cfg.entries[i].seconds;
    }
}

bool ConfigManager::settingsFrom(JsonObjectConst o, Config& cfg) {
    if (!readString(o["hostname"], cfg.hostname) || !hostValid(cfg.hostname, false) ||
        !readString(o["ntp"], cfg.ntp) || !hostValid(cfg.ntp, true) ||
        !readString(o["tz"], cfg.tz) || !timezoneValid(cfg.tz) ||
        !bounded(o["brightness"], 0, 100) || !bounded(o["active"], 1, UINT32_MAX - 1) ||
        cfg.index(o["active"].as<uint32_t>()) < 0 ||
        !getBool(o, "debug", cfg.debug) || !getBool(o, "repairPixels", cfg.repairPixels)) return false;
    if (!o["displaySchedule"].isNull() && !getBool(o, "displaySchedule", cfg.displaySchedule)) return false;
    if (!o["displayOffFrom"].isNull()) {
        if (!bounded(o["displayOffFrom"], 0, 1439)) return false;
        cfg.displayOffFrom = o["displayOffFrom"];
    }
    if (!o["displayOffTo"].isNull()) {
        if (!bounded(o["displayOffTo"], 0, 1439)) return false;
        cfg.displayOffTo = o["displayOffTo"];
    }
    if (cfg.displaySchedule && cfg.displayOffFrom == cfg.displayOffTo) return false;
    cfg.brightness = o["brightness"];
    cfg.active = o["active"];
    return true;
}

void ConfigManager::settingsTo(JsonObject o, const Config& cfg) {
    o["hostname"] = cfg.hostname;
    o["ntp"] = cfg.ntp;
    o["tz"] = cfg.tz;
    o["brightness"] = cfg.brightness;
    o["displaySchedule"] = cfg.displaySchedule;
    o["displayOffFrom"] = cfg.displayOffFrom;
    o["displayOffTo"] = cfg.displayOffTo;
    o["active"] = cfg.active;
    o["debug"] = cfg.debug;
    o["repairPixels"] = cfg.repairPixels;
}

