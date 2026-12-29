#include "NotificationData.h"
#include "ConfigFields.h"
#include <cctype>
using namespace ConfigFields;

namespace {
bool fontFrom(JsonVariantConst value, ScreenFont& font) {
    if (value == "classic") font = ScreenFont::Classic;
    else if (value == "bold") font = ScreenFont::Bold;
    else return false;
    return true;
}
bool textOptions(JsonObjectConst o, ScreenConfig& s) {
    if ((!o["autoScroll"].isNull() && !getBool(o, "autoScroll", s.autoScroll)) ||
        (!o["lowercase"].isNull() && !getBool(o, "lowercase", s.lowercase)) ||
        (!o["nativeScroll"].isNull() && !getBool(o, "nativeScroll", s.nativeScroll)) ||
        (!o["reverseScroll"].isNull() && !getBool(o, "reverseScroll", s.reverseScroll)) ||
        (!o["singlePass"].isNull() && !getBool(o, "singlePass", s.singlePass))) return false;
    if (!o["scale"].isNull()) {
        if (!bounded(o["scale"], 0, 2)) return false;
        s.scale = o["scale"];
    }
    if (!o["pauseMs"].isNull()) {
        if (!bounded(o["pauseMs"], 0, 5000)) return false;
        s.pauseMs = o["pauseMs"];
    }
    if (!o["effectColor"].isNull()) {
        if (!bounded(o["effectColor"], 0, 0xffffff)) return false;
        s.effectColor = o["effectColor"];
    }
    if (!o["textEffect"].isNull()) {
        if (o["textEffect"] == "none") s.textEffect = TextEffect::None;
        else if (o["textEffect"] == "gradient") s.textEffect = TextEffect::Gradient;
        else if (o["textEffect"] == "rainbow") s.textEffect = TextEffect::Rainbow;
        else return false;
    }
    return true;
}
void copyToScreen(const NotificationSettings& n, ScreenConfig& s) {
    s.scale = n.scale; s.autoScroll = n.autoScroll; s.lowercase = n.lowercase;
    s.nativeScroll = n.nativeScroll; s.reverseScroll = n.reverseScroll; s.singlePass = n.singlePass;
    s.pauseMs = n.pauseMs; s.effectColor = n.effectColor; s.textEffect = n.textEffect;
}
void copyFromScreen(NotificationSettings& n, const ScreenConfig& s) {
    n.scale = s.scale; n.autoScroll = s.autoScroll; n.lowercase = s.lowercase;
    n.nativeScroll = s.nativeScroll; n.reverseScroll = s.reverseScroll; n.singlePass = s.singlePass;
    n.pauseMs = s.pauseMs; n.effectColor = s.effectColor; n.textEffect = s.textEffect;
}
}

bool NotificationData::settingsFrom(JsonObjectConst o, NotificationSettings& settings) {
    if (o.isNull()) return false;
    NotificationSettings n = settings;
    if (!getBool(o, "webhookEnabled", n.webhookEnabled) ||
        !bounded(o["duration"], 1, 3600) ||
        !bounded(o["color"], 0, 0xffffff) || !bounded(o["background"], 0, 0xffffff) ||
        !bounded(o["speed"], 0, 120) || !bounded(o["align"], 0, 2) ||
        !getBool(o, "scroll", n.scroll) || !fontFrom(o["font"], n.font)) return false;
    if (!o["endMode"].isNull()) {
        if (o["endMode"] == "duration") n.endOnPasses = false;
        else if (o["endMode"] == "passes") n.endOnPasses = true;
        else return false;
    }
    if (!o["passes"].isNull()) {
        if (!bounded(o["passes"], 1, 100)) return false;
        n.passes = o["passes"];
    }
    n.duration = o["duration"];
    n.color = o["color"]; n.background = o["background"];
    n.speed = o["speed"]; n.align = o["align"];
    ScreenConfig text;
    copyToScreen(n, text);
    if (!textOptions(o, text)) return false;
    copyFromScreen(n, text);
    if (n.singlePass && n.endOnPasses && n.passes != 1) return false;
    if (n.nativeScroll) n.background = 0;
    settings = n;
    return true;
}

void NotificationData::settingsTo(JsonObject o, const NotificationSettings& s, bool) {
    o["webhookEnabled"] = s.webhookEnabled; o["duration"] = s.duration;
    o["endMode"] = s.endOnPasses ? "passes" : "duration"; o["passes"] = s.passes;
    o["color"] = s.color; o["background"] = s.background;
    o["font"] = s.font == ScreenFont::Bold ? "bold" : "classic";
    o["speed"] = s.speed; o["align"] = s.align; o["scroll"] = s.scroll;
    o["scale"] = s.scale; o["autoScroll"] = s.autoScroll; o["lowercase"] = s.lowercase;
    o["nativeScroll"] = s.nativeScroll; o["reverseScroll"] = s.reverseScroll; o["singlePass"] = s.singlePass;
    o["pauseMs"] = s.pauseMs; o["effectColor"] = s.effectColor;
    o["textEffect"] = s.textEffect == TextEffect::Gradient ? "gradient" :
                      s.textEffect == TextEffect::Rainbow ? "rainbow" : "none";
}

bool NotificationData::messageFrom(JsonObjectConst o, const NotificationSettings& d, NotificationMessage& result) {
    if (o.isNull()) return false;
    NotificationMessage m;
    auto& s = m.screen;
    s.clock = false; s.weather = false;
    if (!readString(o["message"], s.text)) return false;
    s.color = d.color; s.background = d.background; s.font = d.font;
    s.speed = d.speed; s.align = d.align; s.scroll = d.scroll;
    copyToScreen(d, s);
    unsigned duration = d.duration;
    if (!o["duration"].isNull()) {
        if (!bounded(o["duration"], 1, 3600)) return false;
        duration = o["duration"];
    }
    if (!o["color"].isNull()) {
        if (!bounded(o["color"], 0, 0xffffff)) return false;
        s.color = o["color"];
    }
    if (!o["background"].isNull()) {
        if (!bounded(o["background"], 0, 0xffffff)) return false;
        s.background = o["background"];
    }
    if (!o["font"].isNull() && !fontFrom(o["font"], s.font)) return false;
    if (!o["speed"].isNull()) {
        if (!bounded(o["speed"], 0, 120)) return false;
        s.speed = o["speed"];
    }
    if (!o["align"].isNull()) {
        if (!bounded(o["align"], 0, 2)) return false;
        s.align = o["align"];
    }
    if (!o["scroll"].isNull() && !getBool(o, "scroll", s.scroll)) return false;
    if (!textOptions(o, s)) return false;
    if (s.nativeScroll) s.background = 0;
    m.endOnPasses = d.endOnPasses;
    m.passes = d.passes;
    if (!o["duration"].isNull() && o["endMode"].isNull() && o["passes"].isNull()) m.endOnPasses = false;
    if (!o["passes"].isNull()) {
        if (!bounded(o["passes"], 1, 100)) return false;
        m.passes = o["passes"];
        if (o["endMode"].isNull()) m.endOnPasses = true;
    }
    if (!o["endMode"].isNull()) {
        if (o["endMode"] == "duration") m.endOnPasses = false;
        else if (o["endMode"] == "passes") m.endOnPasses = true;
        else return false;
    }
    if (s.singlePass && m.endOnPasses && m.passes != 1) return false;
    if (s.singlePass) s.scroll = true;
    // Native text uses a black tail; RGB text can stop at the edge directly.
    s.nativeGap = (s.singlePass || (m.endOnPasses && m.passes == 1)) && s.nativeScroll && !s.pauseMs;
    if (s.nativeGap) s.singlePass = false;
    m.durationMs = duration * 1000;
    result = m;
    return true;
}
