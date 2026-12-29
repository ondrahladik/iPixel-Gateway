#pragma once
#include <esp_http_server.h>
#include "BLEManager.h"
#include "ScreenManager.h"
#include "SystemManager.h"
#include "TimeManager.h"
#include "WiFiManager.h"
#include "WeatherClient.h"
#include "WeatherFallback.h"
#include "NotificationService.h"

class WebServerManager {
public:
    WebServerManager(ConfigManager& cfg, WiFiManager& wifi, BLEManager& ble, TimeManager& time,
                     ScreenManager& screens, Logger& log, SystemManager& system);
    bool begin();
    void tick(uint32_t now);
private:
    struct Reply {
        JsonDocument json;
        unsigned code = 200;
        void error(unsigned status, const char* code, const char* message);
    };
    static esp_err_t handle(httpd_req_t* request);
    esp_err_t serve(httpd_req_t* request);
    esp_err_t ota(httpd_req_t* request);
    void route(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply);
    void status(Reply& reply);
    void display(Reply& reply);
    esp_err_t framebuffer(httpd_req_t* request, bool confirmed);
    void screensRoute(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply);
    void playlistRoute(httpd_method_t method, const String& uri, JsonObjectConst data, Reply& reply);
    bool commit(Reply& reply);
    bool syncPlaylistState(uint32_t now);
    static esp_err_t send(httpd_req_t* request, Reply& reply);
    ConfigManager& config;
    WiFiManager& wifi;
    BLEManager& ble;
    TimeManager& time;
    ScreenManager& screens;
    Logger& log;
    SystemManager& system;
    Config staging;
    Frame snapshot;
    WeatherClient weather;
    WeatherFallback weatherFallback;
    NotificationService notifications;
    SemaphoreHandle_t mutex = nullptr;
    httpd_handle_t server = nullptr;
    uint32_t playlistSaveAttempt = 0;
    bool playlistSaveRetry = false;
    bool wifiWasOnline = false, pattern = false;
};
