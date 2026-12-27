#pragma once
#include <WiFi.h>
#include <DNSServer.h>
#include <Preferences.h>
#include "Logger.h"

class WiFiManager {
public:
    explicit WiFiManager(Logger& logger) : log(logger) {}
    void begin(const char* hostname, const char* key);
    void tick(uint32_t now);
    bool configure(const char* ssid, const char* password, uint32_t now);
    void rename(const char* hostname);
    bool wipe();
    bool portal() const { return ap; }
    bool testing() const { return trial; }
    const char* setupStatus() const { return result; }
private:
    struct Network { char ssid[33]; char password[65]; };
    void startPortal();
    void connect(const Network& network, uint32_t now);
    void connected(uint32_t now);
    Preferences nvs;
    DNSServer dns;
    Logger& log;
    Network stored{}, proposed{};
    char host[33]{}, apKey[33]{};
    const char* result = "idle";
    uint32_t offlineSince = 0, attempt = 0, retry = 5000, deadline = 0;
    bool ap = false, trial = false, applying = false, disconnecting = false, online = false, mdns = false, storage = false;
};
