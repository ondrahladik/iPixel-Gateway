#include "WiFiManager.h"
#include <ESPmDNS.h>

void WiFiManager::begin(const char* hostname, const char* key) {
    storage = nvs.begin("gateway-wifi", false);
    if (storage && nvs.getBytesLength("network") == sizeof(stored)) {
        nvs.getBytes("network", &stored, sizeof(stored));
        stored.ssid[32] = 0;
        stored.password[64] = 0;
    }
    strlcpy(host, hostname, sizeof(host));
    strlcpy(apKey, key, sizeof(apKey));
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.setHostname(host);
    WiFi.mode(WIFI_STA);
    WiFi.STA.setHostname(host);
    offlineSince = millis();
    if (*stored.ssid) connect(stored, offlineSince);
    else startPortal();
}

void WiFiManager::startPortal() {
    if (ap || !*apKey) return;
    WiFi.mode(WIFI_AP_STA);
    ap = WiFi.softAP("iPixel-Gateway", apKey);
    if (ap) {
        dns.start(53, "*", WiFi.softAPIP());
        log.add("Konfigurační AP spuštěn");
    } else log.add("Chyba spuštění AP");
}

void WiFiManager::connect(const Network& network, uint32_t now) {
    attempt = now;
    WiFi.begin(network.ssid, network.password);
}

void WiFiManager::rename(const char* hostname) {
    if (!strcmp(hostname, host)) return;
    if (mdns) MDNS.end();
    mdns = false;
    strlcpy(host, hostname, sizeof(host));
    WiFi.setHostname(host);
    WiFi.STA.setHostname(host);
    if (online) {
        mdns = MDNS.begin(host);
        if (mdns) MDNS.addService("http", "tcp", 80);
    }
}

bool WiFiManager::configure(const char* ssid, const char* password, uint32_t now) {
    if (!storage || trial || !ssid || !password) return false;
    const auto len = strlen(password);
    if (!*ssid || strlen(ssid) > 32 || (len && len < 8) || len > 64) return false;
    if (len == 64) {
        for (size_t i = 0; i < len; ++i)
            if (!isxdigit(static_cast<unsigned char>(password[i]))) return false;
    }
    proposed = {};
    strlcpy(proposed.ssid, ssid, sizeof(proposed.ssid));
    strlcpy(proposed.password, password, sizeof(proposed.password));
    if (!memcmp(&stored, &proposed, sizeof(stored)) && online) {
        proposed = {};
        result = "saved";
        return true;
    }
    startPortal();
    trial = applying = true;
    result = "testing";
    deadline = now + 25000;
    return true;
}

void WiFiManager::connected(uint32_t now) {
    retry = 5000;
    if (!online) {
        online = true;
        mdns = MDNS.begin(host);
        if (mdns) MDNS.addService("http", "tcp", 80);
        log.add("Wi-Fi připojena");
    }
    if (ap && !trial && now - attempt >= 12000) {
        dns.stop();
        WiFi.softAPdisconnect(true);
        ap = false;
    }
}

void WiFiManager::tick(uint32_t now) {
    if (ap) dns.processNextRequest();
    if (applying) {
        applying = false;
        WiFi.disconnect(false, false);
        if (mdns) MDNS.end();
        mdns = online = false;
        offlineSince = now;
        disconnecting = true;
        return;
    }
    const bool linked = WiFi.status() == WL_CONNECTED;
    if (disconnecting) {
        if (!linked) {
            disconnecting = false;
            connect(proposed, now);
            return;
        }
        if (now - offlineSince < 2000) return;
        disconnecting = false;
        result = "failed";
        deadline = now;
    }
    if (trial && linked && int32_t(now - deadline) < 0 && WiFi.SSID() == proposed.ssid) {
        if (!memcmp(&stored, &proposed, sizeof(stored)) ||
            nvs.putBytes("network", &proposed, sizeof(proposed)) == sizeof(proposed)) {
            stored = proposed;
            proposed = {};
            result = "saved";
            trial = false;
        } else {
            result = "storage_error";
            deadline = now;
        }
    }
    if (trial && int32_t(now - deadline) >= 0) {
        if (strcmp(result, "storage_error")) result = "failed";
        trial = false;
        proposed = {};
        WiFi.disconnect(false, false);
        if (*stored.ssid) connect(stored, now);
        return;
    }
    if (linked && !trial) {
        connected(now);
        return;
    }
    if (online) {
        online = false;
        if (mdns) MDNS.end();
        mdns = false;
        offlineSince = attempt = now;
        log.add("Wi-Fi odpojena");
    }
    if (trial) return;
    if ((!*stored.ssid || now - offlineSince >= 120000) && !ap && now - attempt >= 5000) startPortal();
    if (*stored.ssid && now - attempt >= retry) {
        connect(stored, now);
        retry = std::min<uint32_t>(retry * 2, 60000);
    }
}

bool WiFiManager::wipe() {
    return storage && nvs.clear();
}
