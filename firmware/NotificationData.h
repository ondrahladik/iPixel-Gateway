#pragma once
#include "ConfigManager.h"

struct NotificationMessage {
    ScreenConfig screen;
    uint32_t durationMs = 10000;
    uint16_t passes = 1;
    bool endOnPasses = false;
};

namespace NotificationData {
bool settingsFrom(JsonObjectConst object, NotificationSettings& settings);
void settingsTo(JsonObject object, const NotificationSettings& settings, bool includePassword = false);
bool messageFrom(JsonObjectConst object, const NotificationSettings& defaults, NotificationMessage& message);
}
