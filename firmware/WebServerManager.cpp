#include "WebServerManager.h"
#include "WebPage.h"
#include "WebStyle.h"
#include "WebScript.h"
#include <esp_ota_ops.h>
#include <esp_heap_caps.h>
#include <mbedtls/base64.h>
#include <algorithm>
#include <memory>

namespace {
constexpr size_t MaxBody = 8192;


class Lock {
public:
    explicit Lock(SemaphoreHandle_t mutex) : handle(mutex) { xSemaphoreTake(handle, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(handle); }
private:
    SemaphoreHandle_t handle;
};

const char* statusLine(unsigned code) {
    switch (code) {
        case 200: return "200 OK";
        case 201: return "201 Created";
        case 202: return "202 Accepted";
        case 400: return "400 Bad Request";
        case 401: return "401 Unauthorized";
        case 404: return "404 Not Found";
        case 405: return "405 Method Not Allowed";
        case 408: return "408 Request Timeout";
        case 409: return "409 Conflict";
        case 413: return "413 Payload Too Large";
        case 415: return "415 Unsupported Media Type";
        case 422: return "422 Unprocessable Content";
        case 500: return "500 Internal Server Error";
        case 503: return "503 Service Unavailable";
        default: return "500 Internal Server Error";
    }
}

bool header(httpd_req_t* request, const char* key, const char* expected) {
    char value[64];
    return httpd_req_get_hdr_value_str(request, key, value, sizeof(value)) == ESP_OK && !strcmp(value, expected);
}

}

WebServerManager::WebServerManager(ConfigManager& cfg, WiFiManager& network, BLEManager& bt, TimeManager& ntp,
                                   ScreenManager& screen, Logger& logger, SystemManager& sys)
    : config(cfg), wifi(network), ble(bt), time(ntp), screens(screen), log(logger), system(sys) {}

bool WebServerManager::begin() {
    if (!notifications.begin()) log.add("Inicializace notifikací selhala");
    mutex = xSemaphoreCreateMutex();
    if (!mutex) return false;
    httpd_config_t options = HTTPD_DEFAULT_CONFIG();
    options.server_port = 80;
    options.stack_size = 10000;
    options.task_priority = 2;
    options.max_open_sockets = 4;
    options.lru_purge_enable = true;
    options.recv_wait_timeout = 2;
    options.send_wait_timeout = 2;
    options.uri_match_fn = httpd_uri_match_wildcard;
    if (httpd_start(&server, &options) != ESP_OK) return false;
    for (auto method : {HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_DELETE}) {
        httpd_uri_t route{};
        route.uri = "/*";
        route.method = method;
        route.handler = handle;
        route.user_ctx = this;
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            server = nullptr;
            return false;
        }
    }
    return true;
}

bool WebServerManager::syncPlaylistState(uint32_t now) {
    const bool running = screens.playlist.running();
    if (config.playlistStateMatches(running)) {
        playlistSaveRetry = false;
        return true;
    }
    if (config.savePlaylistRunning(running)) {
        playlistSaveRetry = false;
        return true;
    }
    if (!playlistSaveRetry) log.add("Stav sekvence nelze uložit do NVS");
    playlistSaveRetry = true;
    playlistSaveAttempt = now;
    return false;
}

void WebServerManager::tick(uint32_t now) {
    if (mutex && xSemaphoreTake(mutex, 0) != pdTRUE) return;
    wifi.tick(now);
    const auto& cfg = config.get();
    const bool online = WiFi.status() == WL_CONNECTED;
    if (online && !wifiWasOnline) time.configure(cfg.tz, cfg.ntp);
    wifiWasOnline = online;
    system.tick(now);
    std::tm local{};
    const bool valid = time.local(local);
    screens.setScheduledOff(ScreenManager::scheduledOff(cfg, valid ? &local : nullptr), now);
    const int activeIndex = cfg.index(screens.active());
    const char* station = activeIndex >= 0 && (cfg.screens[activeIndex].weather || cfg.screens[activeIndex].composite) && !pattern
        ? cfg.screens[activeIndex].station : nullptr;
    weather.poll(station, online, now);
    NotificationMessage incoming;
    if (!pattern && !screens.isScheduledOff() && notifications.take(incoming)) screens.notify(incoming, now);
    const auto wx = weather.status(now);
    screens.setWeather(wx.reading, wx.station);
    const auto beforeTransfer = ble.status();
    screens.setTransport(beforeTransfer.ms, beforeTransfer.ready, beforeTransfer.inFlight,
                         !beforeTransfer.confirmed || beforeTransfer.desiredId != beforeTransfer.confirmedId);
    const auto fallback = weatherFallback.select(cfg, pattern ? 0 : screens.active(), wx.station,
                                                 !strcmp(wx.source, "esp32"), wx.ageMs, now);
    screens.weatherFallback(fallback.clock, fallback.off, now);
    if (!pattern && screens.tick(cfg, now, valid ? &local : nullptr))
        ble.publish(screens.frame(), screens.scrolling() || screens.animating());
    if (!config.playlistStateMatches(screens.playlist.running()) &&
        (!playlistSaveRetry || now - playlistSaveAttempt >= 30000)) syncPlaylistState(now);
    ble.setAutoOff(screens.isScheduledOff() || (!pattern && screens.fallbackOff()));
    ble.setNative(pattern || screens.isScheduledOff() ? nullptr : screens.nativeText());
    const auto bleState = ble.status();
    if (bleState.nativeRejected) screens.nativeRejected();
    screens.nativeConfirmed(bleState.native, bleState.ready && !bleState.inFlight, now);
    if (mutex) xSemaphoreGive(mutex);
}

void WebServerManager::Reply::error(unsigned status, const char* key, const char* message) {
    code = status;
    json.clear();
    json["error"]["code"] = key;
    json["error"]["message"] = message;
}

esp_err_t WebServerManager::send(httpd_req_t* request, Reply& reply) {
    if (reply.json.overflowed()) reply.error(503, "memory", "Nedostatek paměti.");
    httpd_resp_set_status(request, statusLine(reply.code));
    httpd_resp_set_type(request, "application/json; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    if (reply.code == 401) httpd_resp_set_hdr(request, "WWW-Authenticate", "Bearer");
    String body;
    if (!body.reserve(measureJson(reply.json) + 1)) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, nullptr);
    serializeJson(reply.json, body);
    return httpd_resp_send(request, body.c_str(), body.length());
}

esp_err_t WebServerManager::handle(httpd_req_t* request) {
    return static_cast<WebServerManager*>(request->user_ctx)->serve(request);
}

esp_err_t WebServerManager::serve(httpd_req_t* request) {
    Reply reply;
    String uri(request->uri);
    const int query = uri.indexOf('?');
    if (query >= 0) uri.remove(query);
    if (!uri.startsWith("/api/")) {
        if (request->method != HTTP_GET) {
            reply.error(405, "method", "Nepodporovaná metoda.");
            return send(request, reply);
        }
        httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
        httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; connect-src 'self' http://wxmet.cz https://wxmet.cz; frame-ancestors 'none'; base-uri 'none'");
        if (uri == "/" || uri == "/setup") {
            httpd_resp_set_type(request, "text/html; charset=utf-8");
            return httpd_resp_send(request, WebPage, sizeof(WebPage) - 1);
        }
        if (uri == "/app.css" || uri == "/app.js") {
            const bool js = uri.endsWith(".js");
            httpd_resp_set_type(request, js ? "text/javascript; charset=utf-8" : "text/css; charset=utf-8");
            return httpd_resp_send(request, js ? WebScript : WebStyle, js ? sizeof(WebScript)-1 : sizeof(WebStyle)-1);
        }
        bool captive;
        {
            Lock lock(mutex);
            captive = wifi.portal();
        }
        if (!captive) {
            reply.error(404, "not_found", "Stránka neexistuje.");
            return send(request, reply);
        }
        httpd_resp_set_status(request, "302 Found");
        httpd_resp_set_hdr(request, "Location", "http://192.168.4.1/setup");
        return httpd_resp_send(request, nullptr, 0);
    }
    char auth[64]{};
    if (httpd_req_get_hdr_value_str(request, "Authorization", auth, sizeof(auth)) != ESP_OK ||
        !config.authorized(auth)) {
        reply.error(401, "unauthorized", "Zadejte přístupový klíč.");
        if (request->content_len) httpd_resp_set_hdr(request, "Connection", "close");
        const auto result = send(request, reply);
        return request->content_len ? ESP_FAIL : result;
    }
    if (request->method == HTTP_GET &&
        (uri == "/api/display/framebuffer" || uri == "/api/display/framebuffer/confirmed"))
        return framebuffer(request, uri.endsWith("/confirmed"));
    if (uri == "/api/system/ota" && request->method == HTTP_POST) return ota(request);
    if (request->content_len > (uri == "/api/system/backup" ? 16384 : MaxBody)) {
        reply.error(413, "body_size", "Příliš velký požadavek.");
        send(request, reply);
        return ESP_FAIL;
    }
    JsonDocument input;
    if (request->content_len) {
        if (!header(request, "Content-Type", "application/json") &&
            !header(request, "Content-Type", "application/json; charset=utf-8")) {
            reply.error(415, "content_type", "Použijte application/json.");
            send(request, reply);
            return ESP_FAIL;
        }
        std::unique_ptr<char[]> raw(new (std::nothrow) char[request->content_len + 1]);
        if (!raw) {
            reply.error(503, "memory", "Nedostatek paměti.");
            send(request, reply);
            return ESP_FAIL;
        }
        size_t used = 0;
        const uint32_t start = millis();
        while (used < request->content_len && millis() - start < 6000) {
            const int amount = httpd_req_recv(request, raw.get() + used, request->content_len - used);
            if (amount <= 0) break;
            used += amount;
        }
        if (used != request->content_len) {
            reply.error(408, "timeout", "Neúplný požadavek.");
            send(request, reply);
            return ESP_FAIL;
        }
        if (deserializeJson(input, static_cast<const char*>(raw.get()), used, DeserializationOption::NestingLimit(6)) ||
            !input.is<JsonObject>()) {
            reply.error(400, "json", "Očekáván JSON objekt.");
            return send(request, reply);
        }
    }
    {
        Lock lock(mutex);
        if (request->method != HTTP_GET && system.restarting()) {
            reply.error(409, "restarting", "Brána se restartuje.");
        } else {
            const bool wasRunning = screens.playlist.running();
            route(static_cast<httpd_method_t>(request->method), uri, input.as<JsonObjectConst>(), reply);
            if (request->method != HTTP_GET && reply.code < 400 &&
                !config.playlistStateMatches(screens.playlist.running()) && !syncPlaylistState(millis())) {
                if (!wasRunning && screens.playlist.running()) screens.stopPlaylist(config.get(), millis());
                reply.error(500, "playlist_storage", "Stav sekvence nelze uložit do paměti.");
            }
        }
    }
    return send(request, reply);
}

esp_err_t WebServerManager::ota(httpd_req_t* request) {
    Reply reply;
    const auto partition = esp_ota_get_next_update_partition(nullptr);
    if (!header(request, "Content-Type", "application/octet-stream"))
        reply.error(415, "content_type", "Použijte application/octet-stream.");
    else if (!partition || !request->content_len || request->content_len > partition->size)
        reply.error(413, "firmware_size", "Soubor se nevejde do OTA oddílu.");
    {
        Lock lock(mutex);
        if (system.restarting()) reply.error(409, "restarting", "Brána se restartuje.");
    }
    if (reply.code != 200) { send(request, reply); return ESP_FAIL; }
    esp_ota_handle_t otaHandle;
    const esp_err_t beginResult = esp_ota_begin(partition, OTA_WITH_SEQUENTIAL_WRITES, &otaHandle);
    if (beginResult != ESP_OK) {
        reply.error(500, "ota_begin", "Nelze připravit OTA oddíl.");
        send(request, reply);
        return ESP_FAIL;
    }
    uint8_t chunk[1024];
    size_t left = request->content_len;
    const uint32_t started = millis();
    while (left && millis() - started < 180000) {
        const int n = httpd_req_recv(request, reinterpret_cast<char*>(chunk), std::min(left, sizeof(chunk)));
        if (n <= 0 || esp_ota_write(otaHandle, chunk, n) != ESP_OK) break;
        left -= n;
        vTaskDelay(1);
    }
    if (left) {
        esp_ota_abort(otaHandle);
        reply.error(422, "ota_write", "Neúplný nebo chybný obraz firmwaru.");
        send(request, reply);
        return ESP_FAIL;
    }
    if (esp_ota_end(otaHandle) != ESP_OK || esp_ota_set_boot_partition(partition) != ESP_OK) {
        reply.error(422, "ota_image", "Obraz firmwaru neprošel validací.");
        return send(request, reply);
    }
    {
        Lock lock(mutex);
        system.schedule(millis(), 4000);
    }
    log.add("OTA ověřena, plánován restart");
    reply.code = 202;
    reply.json["ok"] = true;
    return send(request, reply);
}

bool WebServerManager::commit(Reply& reply) {
    if (!config.commit(staging)) {
        reply.error(500, "storage", "Konfiguraci se nepodařilo uložit.");
        return false;
    }
    ble.configure(config.get());
    reply.json["ok"] = true;
    return true;
}

void WebServerManager::status(Reply& reply) {
    auto root = reply.json.to<JsonObject>();
    root["version"] = SystemManager::version;
    root["uptime"] = SystemManager::uptime();
    root["freeHeap"] = ESP.getFreeHeap();
    root["minHeap"] = ESP.getMinFreeHeap();
    root["largestHeapBlock"] = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    root["hostname"] = String(config.get().hostname);
    auto net = root["wifi"].to<JsonObject>();
    const bool connected = WiFi.status() == WL_CONNECTED;
    net["connected"] = connected;
    net["ip"] = connected ? WiFi.localIP().toString() : wifi.portal() ? WiFi.softAPIP().toString() : String();
    if (connected) net["rssi"] = WiFi.RSSI();
    net["portal"] = wifi.portal();
    net["setup"] = wifi.setupStatus();
    std::tm local{};
    char stamp[24] = "--:--:--";
    if (time.local(local)) strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);
    root["time"] = String(stamp);
    root["lastNtpSync"] = time.lastSync();
    root["ntpSynced"] = time.lastSync() != 0;
    root["active"] = screens.active();
    const int index = config.get().index(screens.active());
    if (index >= 0) root["activeName"] = String(config.get().screens[index].name);
    if (index >= 0 && (config.get().screens[index].weather || config.get().screens[index].composite) && !pattern) {
        const auto wx = weather.status(millis());
        const char* station = config.get().screens[index].station;
        root["weatherStation"] = station;
        root["weatherFresh"] = wx.fresh && !strcmp(station, wx.station);
        root["weatherAgeMs"] = wx.ageMs;
    }
    root["pattern"] = pattern;
    root["scrolling"] = !pattern && screens.scrolling();
    if (!pattern && screens.showingComposite()) {
        root["compositeSpeed"] = screens.compositeSpeed();
        root["compositeLevel"] = screens.compositeLevel();
    }
    root["animating"] = !pattern && screens.animating();
    root["playlistRunning"] = screens.playlist.running();
}

void WebServerManager::display(Reply& reply) {
    const auto info = ble.status();
    const auto& cfg = config.get();
    auto root = reply.json.to<JsonObject>();
    root["state"] = info.state;
    root["connected"] = info.connected;
    root["ready"] = info.ready;
    root["scanning"] = info.scanning;
    root["name"] = String(info.connected ? info.name : cfg.displayName);
    root["address"] = String(cfg.address);
    root["addressType"] = cfg.addressType;
    root["brightness"] = cfg.brightness;
    root["power"] = cfg.power;
    root["scheduledOff"] = screens.isScheduledOff();
    root["displaySchedule"] = cfg.displaySchedule;
    root["displayOffFrom"] = cfg.displayOffFrom;
    root["displayOffTo"] = cfg.displayOffTo;
    root["enabled"] = cfg.enabled;
    root["mtu"] = info.mtu;
    root["model"] = info.model;
    root["passwordFlag"] = info.passwordFlag;
    root["firmware"] = String(info.firmware);
    root["confirmed"] = info.confirmed;
    root["nativeText"] = info.native;
    root["desiredId"] = info.desiredId;
    root["confirmedId"] = info.confirmedId;
    if (info.connected) root["rssi"] = info.rssi;
    if (info.model == IPixelProtocol::model96x16) {
        root["width"] = Frame::width;
        root["height"] = Frame::height;
    }
    root["sent"] = info.ok;
    root["failed"] = info.failed;
    root["reconnects"] = info.reconnects;
    root["transferMs"] = info.ms;
    root["inFlight"] = info.inFlight;
    root["pendingFrames"] = info.waiting;
}

esp_err_t WebServerManager::framebuffer(httpd_req_t* request, bool ack) {
    uint32_t id;
    if (!ble.snapshot(ack, snapshot, id)) {
        Reply reply;
        reply.error(ack ? 404 : 503, "no_frame", "Snímek není k dispozici.");
        return send(request, reply);
    }
    // Stream base64 in multiples of three bytes to avoid large temporary heap allocations.
    httpd_resp_set_type(request, "application/json; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    char prefix[160];
    const int n = snprintf(prefix, sizeof(prefix),
        "{\"id\":%lu,\"width\":96,\"height\":16,\"encoding\":\"rgb888-base64\",\"source\":\"%s\",\"data\":\"",
        static_cast<unsigned long>(id), ack ? "confirmed" : "desired");
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(prefix) ||
        httpd_resp_send_chunk(request, prefix, n) != ESP_OK) return ESP_FAIL;
    constexpr size_t input = 768;
    static_assert(Frame::bytes % 3 == 0 && input % 3 == 0);
    unsigned char encoded[input / 3 * 4 + 1];
    for (size_t offset = 0; offset < Frame::bytes; offset += input) {
        size_t written = 0;
        const size_t count = std::min(input, Frame::bytes - offset);
        if (mbedtls_base64_encode(encoded, sizeof(encoded), &written, snapshot.rgb.data() + offset, count) ||
            httpd_resp_send_chunk(request, reinterpret_cast<const char*>(encoded), written) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_send_chunk(request, "\"}", 2) != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

