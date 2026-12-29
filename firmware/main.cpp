#include "WebServerManager.h"

namespace {
ConfigManager config;
Logger logger;
WiFiManager network(logger);
BLEManager ble(logger);
TimeManager timeManager;
ScreenManager screens;
SystemManager systemManager;
WebServerManager web(config, network, ble, timeManager, screens, logger, systemManager);

void serialCommands() {
    static char command[16]{};
    static size_t length = 0;
    static bool overflow = false;
    for (int i = 0; i < 32 && Serial.available(); ++i) {
        const int c = Serial.read();
        if (c == '\r' || c == '\n') {
            if (!overflow && length == 3 && !memcmp(command, "key", 3)) {
                if (*config.token()) Serial.println(config.token());
                else Serial.println("Chyba NVS");
            }
            length = 0;
            overflow = false;
        } else if (length < sizeof(command)) command[length++] = c;
        else overflow = true;
    }
}
}

void setup() {
    Serial.begin(115200);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    if (!config.begin()) logger.add("Chyba otevření NVS");
    const auto& cfg = config.get();
    network.begin(cfg.hostname, config.token());
    timeManager.begin();
    if (!ble.begin()) logger.add("Spuštění BLE úlohy selhalo");
    ble.configure(cfg);
    screens.activate(cfg, cfg.active, millis());
    const bool legacyAutostart = cfg.playlistMode != PlaylistMode::Interval && cfg.scheduleAutostart;
    if (PlaylistManager::resumeOnBoot(config.hasPlaylistState(), config.savedPlaylistRunning(), legacyAutostart)) {
        const bool started = screens.startPlaylist(cfg, millis());
        if (!config.savePlaylistRunning(started)) logger.add("Stav sekvence nelze uložit");
        if (!started) logger.add("Sekvenci nelze obnovit, seznam je prázdný");
    }
    screens.tick(cfg, millis(), nullptr);
    ble.publish(screens.frame());
    if (!web.begin()) logger.add("Spuštění HTTP serveru selhalo");
    logger.add("iPixel Gateway %s", SystemManager::version);
    Serial.println("iPixel Gateway. Pristupovy klic vyzada prikaz key.");
}

void loop() {
    serialCommands();
    web.tick(millis());
    vTaskDelay(pdMS_TO_TICKS(10) + 1);
}
