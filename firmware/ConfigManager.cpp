#include "ConfigManager.h"
#include <esp_random.h>
#include "ConfigFields.h"
#include <memory>

using namespace ConfigFields;
#include <cstring>

namespace {
String encode(const Config& cfg) {
    JsonDocument doc;
    ConfigManager::backupTo(doc.to<JsonObject>(), cfg, true);
    String result;
    if (!doc.overflowed()) serializeJson(doc, result);
    return result;
}

bool decode(const String& blob, Config& cfg) {
    JsonDocument doc;
    return !deserializeJson(doc, blob) && ConfigManager::backupFrom(doc.as<JsonObjectConst>(), cfg);
}
}

bool ConfigManager::begin() {
    storage = nvs.begin("gateway", false);
    if (!storage) return false;
    playlistStatePresent = nvs.isKey("playlistRun");
    playlistRunning = playlistStatePresent && nvs.getBool("playlistRun", false);
    const size_t size = nvs.getBytesLength("config");
    if (size && size <= 8192) {
        std::unique_ptr<char[]> raw(new (std::nothrow) char[size + 1]);
        if (raw && nvs.getBytes("config", raw.get(), size) == size) {
            raw[size] = 0;
            Config loaded;
            lastSaved = String(raw.get(), size);
            if (decode(lastSaved, loaded)) current = loaded;
            else lastSaved = "";
        }
    }
    if (nvs.getString("admin", secret, sizeof(secret)) == sizeof(secret)) return true;
    uint8_t random[16];
    esp_fill_random(random, sizeof(random));
    for (size_t i = 0; i < sizeof(random); ++i) snprintf(secret + i * 2, 3, "%02x", random[i]);
    if (nvs.putString("admin", secret) != 32) {
        secret[0] = 0;
        return false;
    }
    return true;
}

bool ConfigManager::commit(const Config& next) {
    if (!storage) return false;
    const String encoded = encode(next);
    if (!encoded.length() || encoded.length() > 8192) return false;
    if (encoded == lastSaved) return true;
    if (nvs.putBytes("config", encoded.c_str(), encoded.length()) != encoded.length()) return false;
    lastSaved = encoded;
    current = next;
    return true;
}

bool ConfigManager::savePlaylistRunning(bool running) {
    if (!storage) return false;
    if (playlistStatePresent && playlistRunning == running) return true;
    if (nvs.putBool("playlistRun", running) != 1) return false;
    playlistStatePresent = true;
    playlistRunning = running;
    return true;
}

bool ConfigManager::wipe() {
    if (!storage || !nvs.clear()) return false;
    playlistStatePresent = playlistRunning = false;
    return true;
}

bool ConfigManager::authorized(const String& value) const {
    if (!secret[0] || value.length() != 39 || !value.startsWith("Bearer ")) return false;
    unsigned diff = 0;
    for (size_t i = 0; i < 32; ++i) diff |= value[i + 7] ^ secret[i];
    return diff == 0;
}
