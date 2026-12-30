#include "ConfigManager.h"
#include <esp_random.h>
#include "ConfigFields.h"
#include "ConfigStorage.h"
#include <memory>

using namespace ConfigFields;
#include <cstring>

namespace {
// ArduinoJson's String writer uses C strings, so binary output needs a length-aware writer.
struct BinaryWriter {
    String& target;
    size_t write(uint8_t byte) { return target.concat(static_cast<char>(byte)) ? 1 : 0; }
    size_t write(const uint8_t* bytes, size_t count) {
        return target.concat(reinterpret_cast<const char*>(bytes), count) ? count : 0;
    }
};

String encode(const Config& cfg) {
    JsonDocument doc;
    ConfigManager::backupTo(doc.to<JsonObject>(), cfg, true);
    String result;
    if (doc.overflowed() || !ConfigStorage::transform(doc, true)) return result;
    const size_t size = measureMsgPack(doc);
    if (size > MaxStoredConfigBytes || !result.reserve(size)) return String();
    BinaryWriter writer{result};
    if (serializeMsgPack(doc, writer) != size || result.length() != size) return String();
    return result;
}

bool decode(const char* bytes, size_t size, Config& cfg) {
    JsonDocument doc;
    // Existing installations may contain the legacy JSON representation.
    const bool legacy = bytes[0] == '{';
    const auto error = legacy ? deserializeJson(doc, bytes, size) : deserializeMsgPack(doc, bytes, size);
    if (error || (!legacy && !ConfigStorage::transform(doc, false))) return false;
    return ConfigManager::backupFrom(doc.as<JsonObjectConst>(), cfg);
}
}

bool ConfigManager::begin() {
    storage = nvs.begin("gateway", false);
    if (!storage) return false;
    playlistStatePresent = nvs.isKey("playlistRun");
    playlistRunning = playlistStatePresent && nvs.getBool("playlistRun", false);
    const size_t size = nvs.getBytesLength("config");
    if (size && size <= MaxStoredConfigBytes) {
        std::unique_ptr<char[]> raw(new (std::nothrow) char[size + 1]);
        if (raw && nvs.getBytes("config", raw.get(), size) == size) {
            raw[size] = 0;
            std::unique_ptr<Config> loaded(new (std::nothrow) Config);
            if (loaded && decode(raw.get(), size, *loaded)) {
                lastSaved = String(raw.get(), size);
                current = *loaded;
            }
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
    if (!encoded.length() || encoded.length() > MaxStoredConfigBytes) return false;
    if (encoded.length() == lastSaved.length() && !memcmp(encoded.c_str(), lastSaved.c_str(), encoded.length())) return true;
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
