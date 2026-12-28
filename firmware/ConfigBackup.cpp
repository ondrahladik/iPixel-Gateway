#include "ConfigManager.h"
#include "ConfigFields.h"
#include "NotificationData.h"
#include <cstring>

using namespace ConfigFields;

void ConfigManager::backupTo(JsonObject doc, const Config& cfg, bool includeSecrets) {
    doc["schema"] = 1;
    NotificationData::settingsTo(doc["notifications"].to<JsonObject>(), cfg.notifications, includeSecrets);
    doc["nextId"] = cfg.nextId;
    doc["address"] = cfg.address;
    doc["displayName"] = cfg.displayName;
    doc["addressType"] = cfg.addressType;
    doc["enabled"] = cfg.enabled;
    doc["power"] = cfg.power;
    settingsTo(doc["settings"].to<JsonObject>(), cfg);
    playlistTo(doc["playlist"].to<JsonObject>(), cfg);
    auto screens = doc["screens"].to<JsonArray>();
    for (size_t i = 0; i < cfg.screenCount; ++i) screenTo(screens.add<JsonObject>(), cfg.screens[i]);
}

bool ConfigManager::backupFrom(JsonObjectConst doc, Config& cfg) {
    if (doc["schema"] != 1) return false;
    auto screens = doc["screens"].as<JsonArrayConst>();
    if (!screens.size() || screens.size() > MaxScreens) return false;
    if (!doc["notifications"].isNull() &&
        !NotificationData::settingsFrom(doc["notifications"].as<JsonObjectConst>(), cfg.notifications)) return false;
    cfg.screenCount = 0;
    uint32_t maxId = 0;
    for (JsonObjectConst item : screens) {
        if (!bounded(item["id"], 1, UINT32_MAX - 1)) return false;
        const uint32_t id = item["id"];
        if (cfg.index(id) >= 0) return false;
        auto& screen = cfg.screens[cfg.screenCount++];
        screen = {};
        screen.id = id;
        if (!screenFrom(item, screen)) return false;
        if (id > maxId) maxId = id;
    }
    if (!bounded(doc["nextId"], maxId + 1, UINT32_MAX)) return false;
    cfg.nextId = doc["nextId"];
    if (!readString(doc["address"], cfg.address, true) ||
        (*cfg.address && !macValid(cfg.address)) || !bounded(doc["addressType"], 0, 3) ||
        !readString(doc["displayName"], cfg.displayName, true) ||
        !getBool(doc, "enabled", cfg.enabled) || !getBool(doc, "power", cfg.power)) return false;
    cfg.addressType = doc["addressType"];
    return settingsFrom(doc["settings"].as<JsonObjectConst>(), cfg) &&
           playlistFrom(doc["playlist"].as<JsonObjectConst>(), cfg);
}
