#include "WebServerManager.h"
#include "NotificationData.h"

namespace {
constexpr char screenBase[] = "/api/screens";

bool validString(JsonVariantConst value) {
    return value.is<const char*>() && strlen(value.as<const char*>()) == value.as<JsonString>().size();
}

bool readId(const String& url, uint32_t& id, bool& activate) {
    const char* c = url.c_str() + sizeof(screenBase);
    id = 0;
    for (; *c >= '0' && *c <= '9'; ++c) {
        const uint64_t next = uint64_t(id) * 10 + (*c - '0');
        if (next >= UINT32_MAX) return false;
        id = next;
    }
    activate = !strcmp(c, "/activate");
    return id && (!*c || activate);
}
}

void WebServerManager::screensRoute(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply) {
    const auto& cfg = config.get();
    const uint32_t now = millis();
    if (uri == screenBase) {
        if (method == HTTP_GET) {
            auto list = reply.json["screens"].to<JsonArray>();
            for (size_t i = 0; i < cfg.screenCount; ++i)
                ConfigManager::screenTo(list.add<JsonObject>(), cfg.screens[i]);
            reply.json["active"] = screens.active();
        } else if (method != HTTP_POST) {
            reply.error(405, "method", "Nepodporovaná metoda.");
        } else if (cfg.screenCount >= MaxScreens || cfg.nextId == UINT32_MAX) {
            reply.error(409, "screen_limit", "Dosažen limit obrazovek.");
        } else {
            staging = cfg;
            auto& item = staging.screens[staging.screenCount++];
            item = {};
            item.id = staging.nextId++;
            if (!ConfigManager::screenFrom(data, item)) {
                reply.error(422, "screen", "Neplatné nastavení obrazovky.");
            } else if (commit(reply)) {
                reply.code = 201;
                reply.json["id"] = item.id;
            }
        }
        return;
    }
    uint32_t id;
    bool activate;
    const int index = readId(uri, id, activate) ? cfg.index(id) : -1;
    if (index < 0) {
        reply.error(404, "screen", "Obrazovka neexistuje.");
        return;
    }
    staging = cfg;
    if (activate && method == HTTP_POST) {
        staging.active = id;
        if (commit(reply)) {
            pattern = false;
            screens.cancelPlaylist();
            screens.activate(cfg, id, now);
        }
    } else if (!activate && method == HTTP_PUT) {
        if (!ConfigManager::screenFrom(data, staging.screens[index])) {
            reply.error(422, "screen", "Neplatné nastavení obrazovky.");
        } else if (commit(reply) && screens.active() == id) {
            pattern = false;
            screens.activate(cfg, id, now);
        }
    } else if (!activate && method == HTTP_DELETE) {
        if (cfg.screenCount == 1) {
            reply.error(409, "last_screen", "Brána potřebuje alespoň jednu obrazovku.");
            return;
        }
        for (size_t i = index + 1; i < staging.screenCount; ++i) staging.screens[i-1] = staging.screens[i];
        --staging.screenCount;
        uint8_t kept = 0;
        for (size_t i = 0; i < staging.entryCount; ++i)
            if (staging.entries[i].id != id) staging.entries[kept++] = staging.entries[i];
        staging.entryCount = kept;
        kept = 0;
        for (size_t i = 0; i < staging.scheduleCount; ++i)
            if (staging.schedule[i].id != id) staging.schedule[kept++] = staging.schedule[i];
        staging.scheduleCount = kept;
        if (staging.active == id) staging.active = staging.screens[0].id;
        if (commit(reply)) {
            screens.cancelPlaylist();
            pattern = false;
            screens.activate(cfg, screens.active() == id ? cfg.active : screens.active(), now);
        }
    } else reply.error(405, "method", "Nepodporovaná metoda.");
}

void WebServerManager::playlistRoute(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply) {
    const auto& cfg = config.get();
    if (method == HTTP_GET && uri == "/api/playlist") {
        ConfigManager::playlistTo(reply.json.to<JsonObject>(), cfg);
        reply.json["running"] = screens.playlist.running();
        if (screens.playlist.running() && screens.playlist.index() != PlaylistManager::NoPosition)
            reply.json["index"] = screens.playlist.index();
        if (screens.playlist.running() && screens.playlist.overrideIndex() != PlaylistManager::NoPosition)
            reply.json["scheduleIndex"] = screens.playlist.overrideIndex();
    } else if (method == HTTP_PUT && uri == "/api/playlist") {
        staging = cfg;
        if (!ConfigManager::playlistFrom(data, staging)) reply.error(422, "playlist", "Neplatné položky sekvence.");
        else {
            const bool running = screens.playlist.running();
            if (commit(reply) && running) {
                const uint32_t now = millis();
                screens.stopPlaylist(cfg, now);
                screens.startPlaylist(cfg, now);
            }
        }
    } else if (method == HTTP_POST && uri == "/api/playlist/start") {
        const bool started = screens.startPlaylist(cfg, millis());
        if (!started) {
            reply.error(409, "empty_playlist", "Vybraný režim sekvence je prázdný.");
        } else {
            pattern = false;
            reply.json["ok"] = true;
        }
    } else if (method == HTTP_POST && uri == "/api/playlist/stop") {
        screens.stopPlaylist(cfg, millis());
        reply.json["ok"] = true;
    } else reply.error(405, "method", "Nepodporovaná metoda.");
}

void WebServerManager::route(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply) {
    if (uri == "/api/notifications" || uri == "/api/notifications/config") {
        const auto& cfg = config.get();
        if (method == HTTP_GET && uri == "/api/notifications/config") {
            NotificationData::settingsTo(reply.json.to<JsonObject>(), cfg.notifications);
        } else if (method == HTTP_PUT && uri == "/api/notifications/config") {
            staging = cfg;
            if (!NotificationData::settingsFrom(data, staging.notifications))
                reply.error(422, "notifications", "Neplatné nastavení notifikací.");
            else commit(reply);
        } else if (method == HTTP_POST && uri == "/api/notifications") {
            if (!cfg.notifications.webhookEnabled) { reply.error(409, "webhook_disabled", "Webhook je vypnutý."); return; }
            if (pattern) { reply.error(409, "pattern", "Nejdřív ukončete testovací vzor."); }
            else if (!notifications.submit(data, cfg.notifications))
                reply.error(422, "message", "Neplatná zpráva nebo služba není dostupná.");
            else { reply.code = 202; reply.json["ok"] = true; }
        } else reply.error(405, "method", "Nepodporovaná metoda.");
        return;
    }
    if (uri.startsWith("/api/timers/")) {
        const auto& cfg = config.get();
        const char* p = uri.c_str() + strlen("/api/timers/");
        uint32_t id = 0;
        bool valid = *p != 0;
        for (; *p && valid; ++p) {
            if (*p < '0' || *p > '9' || uint64_t(id) * 10 + (*p - '0') >= UINT32_MAX) valid = false;
            else id = id * 10 + (*p - '0');
        }
        const int index = valid ? cfg.index(id) : -1;
        if (index < 0 || (!cfg.screens[index].timer && !cfg.screens[index].stopwatch)) {
            reply.error(404, "timer", "Časovač nebo stopky neexistují.");
            return;
        }
        const auto& item = cfg.screens[index];
        screens.timers.retain(cfg);
        const uint32_t now = millis();
        if (method == HTTP_POST) {
            if (item.timer && item.timerFixed) {
                reply.error(409, "fixed_timer", "Časovač podle času dne nemá ruční ovládání.");
                return;
            }
            const char* action = data["action"] | "";
            TimeControls::Action command;
            if (!strcmp(action, "start")) command = TimeControls::Action::Start;
            else if (!strcmp(action, "pause")) command = TimeControls::Action::Pause;
            else if (!strcmp(action, "reset")) command = TimeControls::Action::Reset;
            else { reply.error(422, "action", "Použijte start, pause nebo reset."); return; }
            screens.timers.control(item, command, now);
            reply.code = 202;
        } else if (method != HTTP_GET) {
            reply.error(405, "method", "Nepodporovaná metoda.");
            return;
        }
        screens.timers.retain(cfg);
        screens.timers.tick(now);
        const auto& state = screens.timers.get(item, now);
        reply.json["running"] = state.running;
        reply.json["elapsedMs"] = state.elapsedMs;
        reply.json["remainingMs"] = item.timer && !item.timerFixed ? state.limitMs - state.elapsedMs : 0;
        reply.json["fixed"] = item.timer && item.timerFixed;
        return;
    }
    if (uri == screenBase || uri.startsWith("/api/screens/")) {
        screensRoute(method, uri, data, reply);
        return;
    }
    if (uri == "/api/playlist" || uri == "/api/playlist/start" || uri == "/api/playlist/stop") {
        playlistRoute(method, uri, data, reply);
        return;
    }
    const auto& cfg = config.get();
    if (method == HTTP_GET) {
        if (uri == "/api/status") status(reply);
        else if (uri == "/api/display") display(reply);
        else if (uri == "/api/settings") ConfigManager::settingsTo(reply.json.to<JsonObject>(), cfg);
        else if (uri == "/api/weather") {
            const auto wx = weather.status(millis());
            reply.json["station"] = wx.station;
            reply.json["busy"] = wx.busy;
            reply.json["fresh"] = wx.fresh;
            reply.json["ageMs"] = wx.ageMs;
            reply.json["httpCode"] = wx.httpCode;
            reply.json["source"] = wx.source;
            reply.json["networkError"] = wx.networkError;
            reply.json["heapBefore"] = wx.heapBefore;
            reply.json["largestBlock"] = wx.largestBlock;
            reply.json["requiredHeap"] = WeatherClient::requiredHeap();
            reply.json["stackFree"] = wx.stackFree;
            const char* keys[] = {"temperature", "humidity", "pressure"};
            const float values[] = {wx.reading.temperature, wx.reading.humidity, wx.reading.pressure};
            for (size_t i = 0; i < 3; ++i) {
                if (wx.reading.present[i]) reply.json[keys[i]] = values[i];
                else reply.json[keys[i]] = nullptr;
            }
        }
        else if (uri == "/api/system/backup") ConfigManager::backupTo(reply.json.to<JsonObject>(), cfg);
        else if (uri == "/api/logs") log.exportTo(reply.json["events"].to<JsonArray>());
        else if (uri == "/api/ble/devices") {
            BLEManager::Device entries[BLEManager::MaxDevices]{};
            const size_t count = ble.devices(entries);
            const auto info = ble.status();
            reply.json["scanning"] = info.scanning;
            auto array = reply.json["devices"].to<JsonArray>();
            for (size_t i = 0; i < count; ++i) {
                auto item = array.add<JsonObject>();
                item["name"] = String(entries[i].name);
                item["address"] = String(entries[i].address);
                item["type"] = entries[i].type;
                item["rssi"] = entries[i].rssi;
            }
        } else reply.error(404, "not_found", "Endpoint neexistuje nebo nepodporuje GET.");
        return;
    }
    staging = cfg;
    if (method == HTTP_PUT && uri == "/api/system/backup") {
        staging = Config{};
        if (!ConfigManager::backupFrom(data, staging)) {
            reply.error(422, "backup", "Neplatná nebo nepodporovaná záloha.");
            return;
        }
        if (commit(reply)) {
            pattern = false;
            screens.cancelPlaylist();
            screens.activate(cfg, cfg.active, millis());
            wifi.rename(cfg.hostname);
            time.configure(cfg.tz, cfg.ntp);
        }
        return;
    }
    if (method == HTTP_PUT && uri == "/api/settings") {
        if (!ConfigManager::settingsFrom(data, staging)) {
            reply.error(422, "settings", "Neplatný název, časové pásmo nebo jiné nastavení.");
            return;
        }
        const bool updateTime = strcmp(staging.tz, cfg.tz) || strcmp(staging.ntp, cfg.ntp);
        const bool activate = staging.active != cfg.active;
        if (commit(reply)) {
            wifi.rename(cfg.hostname);
            if (updateTime) time.configure(cfg.tz, cfg.ntp);
            if (activate) {
                pattern = false;
                screens.cancelPlaylist();
                screens.activate(cfg, cfg.active, millis());
            }
        }
        return;
    }
    if (method != HTTP_POST) {
        reply.error(405, "method", "Nepodporovaná metoda.");
        return;
    }
    reply.code = 202;
    reply.json["ok"] = true;
    if (uri == "/api/display/brightness") {
        if (!data["value"].is<unsigned>() || data["value"].as<unsigned>() > 100)
            reply.error(422, "brightness", "Jas musí být celé číslo od 0 do 100.");
        else {
            staging.brightness = data["value"];
            commit(reply);
        }
    } else if (uri == "/api/display/schedule") {
        if (!data["enabled"].is<bool>() || !data["from"].is<unsigned>() || !data["to"].is<unsigned>() ||
            data["from"].as<unsigned>() > 1439 || data["to"].as<unsigned>() > 1439 ||
            (data["enabled"].as<bool>() && data["from"] == data["to"])) {
            reply.error(422, "schedule", "Zadejte dva různé časy v rozsahu 00:00–23:59.");
        } else {
            staging.displaySchedule = data["enabled"];
            staging.displayOffFrom = data["from"];
            staging.displayOffTo = data["to"];
            commit(reply);
        }
    } else if (uri == "/api/display/power") {
        if (!data["on"].is<bool>()) reply.error(422, "power", "Očekáváno on typu boolean.");
        else {
            staging.power = data["on"];
            commit(reply);
        }
    } else if (uri == "/api/display/clear" || uri == "/api/display/resume") {
        pattern = false;
        screens.cancelPlaylist();
        if (uri.endsWith("/clear")) {
            screens.clear(millis());
            snapshot.clear(0);
            ble.publish(snapshot);
        } else {
            screens.activate(cfg, screens.active(), millis());
            std::tm local{};
            const bool valid = time.local(local);
            screens.tick(cfg, millis(), valid ? &local : nullptr);
            ble.publish(screens.frame(), screens.scrolling());
        }
    } else if (uri == "/api/display/pattern") {
        if (!cfg.debug) {
            reply.error(409, "diagnostics", "Nejdřív zapněte diagnostický režim.");
            return;
        }
        pattern = true;
        screens.cancelPlaylist();
        snapshot.clear(0x121212);
        snapshot.rect(0,0,96,1,0x444444);
        snapshot.rect(0,15,96,1,0x44aa44);
        snapshot.pixel(0,0,0xff0000);
        snapshot.pixel(1,0,0x00ff00);
        snapshot.pixel(2,0,0x0000ff);
        snapshot.pixel(95,0,0xffffff);
        for (int x = 7; x < 96; x += 8) snapshot.rect(x,1,1,14,0x3322aa);
        ble.publish(snapshot);
    } else if (uri == "/api/display/reinitialize") {
        if (!cfg.enabled || !*cfg.address) reply.error(409, "display", "Vyberte a připojte displej.");
        else ble.reinitialize();
    } else if (uri == "/api/ble/scan") {
        if (!ble.scan()) reply.error(409, "scan", "Sken už běží nebo BLE není dostupné.");
    } else if (uri == "/api/ble/connect") {
        if (!validString(data["address"]) || !ConfigManager::macValid(data["address"].as<const char*>()) ||
            !data["type"].is<unsigned>() || data["type"].as<unsigned>() > 3) {
            reply.error(422, "address", "Neplatná MAC adresa nebo typ adresy BLE.");
            return;
        }
        strlcpy(staging.address, data["address"].as<const char*>(), sizeof(staging.address));
        staging.addressType = data["type"];
        staging.displayName[0] = 0;
        BLEManager::Device entries[BLEManager::MaxDevices]{};
        const size_t count = ble.devices(entries);
        for (size_t i = 0; i < count; ++i)
            if (!strcasecmp(entries[i].address, staging.address) && entries[i].type == staging.addressType) {
                strlcpy(staging.displayName, entries[i].name, sizeof(staging.displayName));
                break;
            }
        if (!*staging.displayName && !strcasecmp(cfg.address, staging.address) && cfg.addressType == staging.addressType)
            strlcpy(staging.displayName, cfg.displayName, sizeof(staging.displayName));
        if (!*staging.displayName) strlcpy(staging.displayName, staging.address, sizeof(staging.displayName));
        staging.enabled = true;
        if (commit(reply)) ble.reinitialize();
    } else if (uri == "/api/ble/disconnect") {
        staging.enabled = false;
        commit(reply);
    } else if (uri == "/api/settings/wifi") {
        if (!validString(data["ssid"]) || !validString(data["password"]) ||
            !wifi.configure(data["ssid"].as<const char*>(), data["password"].as<const char*>(), millis()))
            reply.error(wifi.testing() ? 409 : 422, "wifi", "Neplatné údaje Wi-Fi nebo již probíhá ověření.");
    } else if (uri == "/api/system/restart") {
        system.schedule(millis(), 4000);
    } else if (uri == "/api/system/factory-reset") {
        const char* confirm = data["confirm"] | "";
        if (strcmp(confirm, "RESET ESP32")) reply.error(422, "confirmation", "Vyžadováno potvrzení RESET ESP32.");
        else if (!wifi.wipe() || !config.wipe()) reply.error(500, "storage", "Obnovení konfigurace selhalo.");
        else system.schedule(millis(), 4000);
    } else reply.error(404, "not_found", "Endpoint neexistuje.");
}
