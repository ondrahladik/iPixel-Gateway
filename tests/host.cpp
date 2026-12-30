#include "ConfigStorage.h"
#include "ClockScreen.h"
#include "ConfigManager.h"
#include "FontManager.h"
#include "IPixelProtocol.h"
#include "NativeText.h"
#include "TextStyle.h"
#include "PlaylistManager.h"
#include "ScreenManager.h"
#include "WeatherScreen.h"
#include "WeatherPolicy.h"
#include "WeatherFallback.h"
#include "NotificationData.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static void packetTest() {
    using namespace IPixelProtocol;
    const auto* sample = reinterpret_cast<const uint8_t*>("123456789");
    assert(crc32(sample, 9) == 0xcbf43926);
    Frame frame;
    ImagePacket packet;
    encodeImage(frame, packet);
    const uint8_t expected[] = {0x0f,0x12,2,0,0,0,0x12,0,0,0x7d,0x28,0x0c,0x95,0,0};
    assert(!memcmp(packet.data(), expected, sizeof(expected)));
    assert(packet.size() == 4623);
    frame.pixel(0,0,0x12a5ff);
    frame.pixel(95,15,0x314159);
    encodeImage(frame, packet);
    assert(packet[15] == 0x12 && packet[16] == 0xa5 && packet[17] == 0xff);
    assert(packet[4620] == 0x31 && packet[4621] == 0x41 && packet[4622] == 0x59);
    const uint8_t ack[] = {5,0,2,0,3};
    assert(matches(ack, sizeof(ack), image));
    assert(!matches(ack, 4, image));
    assert(!matches(ack, sizeof(ack), brightness));
    assert(attPayload(23) == 20 && attPayload(247) == 244 && attPayload(503) == 500 && attPayload(517) == 512);
    puts("CRC, paket 96x16, RGB, ATT a notifikace: OK");
}

static void graphicsTest() {
    Frame frame{}, previous{};
    assert(frame == previous);
    frame.pixel(-1,0,0xff1111);
    frame.pixel(96,15,0xff1111);
    frame.pixel(95,16,0xff1111);
    assert(frame == previous);
    frame.clear(0x123456);
    assert(frame.rgb[0] == 0x12 && frame.rgb[Frame::bytes - 1] == 0x56);
    frame.clear(0);
    FontManager::draw(frame, "čŽů", 0, 0, 2, 0xffffff);
    assert(FontManager::measure("čŽů", 2) == 34 && !(previous == frame));
    assert(frame.rgb[2 * 3] == 255);
    Frame replacement;
    previous.clear(0);
    FontManager::draw(previous, "?", 0, 0, 1, 0xff0000);
    FontManager::draw(replacement, "🙂", 0, 0, 1, 0xff0000);
    assert(previous == replacement);
    puts("Framebuffer, ořez, česká diakritika a náhradní znak: OK");
}

static void clockTest() {
    Frame midnight, end, placeholder, blink;
    std::tm local{};
    ScreenConfig cfg;
    cfg.color = 0xffffff;
    cfg.font = ScreenFont::Segment;
    ClockScreen::draw(midnight, &local, cfg);
    local.tm_hour = 23; local.tm_min = 59; local.tm_sec = 59;
    ClockScreen::draw(end, &local, cfg);
    cfg.blink = true;
    ClockScreen::draw(blink, &local, cfg);
    ClockScreen::draw(placeholder, nullptr, cfg);
    const auto pixel = [](const Frame& f, int x, int y) { return f.rgb[(y * Frame::width + x) * 3]; };
    assert(pixel(midnight, 1, 3) == 255 && !pixel(end, 1, 3));
    assert(!pixel(midnight, 82, 7) && pixel(end, 82, 7) == 255);
    assert(pixel(end, 31, 4) == 255 && !pixel(blink, 31, 4));
    assert(pixel(placeholder, 3, 7) == 255 && !pixel(placeholder, 3, 1));
    assert(!(end == midnight) && !(placeholder == midnight));
    Frame bitmap;
    cfg.font = ScreenFont::Bitmap;
    cfg.colonColor = 0x005500;
    cfg.blink = false;
    local.tm_hour = 10;
    ClockScreen::draw(bitmap, &local, cfg);
    assert(pixel(bitmap, 4, 3) == 255 && pixel(bitmap, 4, 13) == 255);  // flag and foot of 1
    assert(pixel(bitmap, 31, 4) == 0 && bitmap.rgb[(4 * Frame::width + 31) * 3 + 1] == 0x55);
    cfg.blink = true;
    ClockScreen::draw(bitmap, &local, cfg);
    assert(bitmap.rgb[(4 * Frame::width + 31) * 3 + 1] == 0);
    puts("00:00:00, 23:59:59, --:--:--, bitmapová 1 a barva i blikání dvojteček: OK");
}

static void playlistTest() {
    static_assert(!PlaylistManager::resumeOnBoot(false, false, false));
    static_assert(PlaylistManager::resumeOnBoot(false, false, true));
    static_assert(PlaylistManager::resumeOnBoot(true, true, false));
    static_assert(!PlaylistManager::resumeOnBoot(true, false, true));
    PlaylistManager playlist;
    assert(!playlist.start(0, 0));
    const uint32_t nearWrap = UINT32_MAX - 100;
    assert(playlist.start(2, nearWrap));
    assert(!playlist.advance(2, false, 1, 800));
    assert(playlist.advance(2, false, 1, 1100));
    assert(playlist.index() == 1);
    assert(!playlist.advance(2, false, 1, 2100) && !playlist.running());
    assert(playlist.start(1, 0));
    assert(playlist.advance(1, true, 1, 1000));
    assert(playlist.index() == 0 && playlist.running());
    playlist.stop();
    assert(!playlist.advance(1, true, 1, 3000));
    Config cfg;
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.tick(cfg, 0, nullptr));
    assert(!manager.tick(cfg, 100, nullptr));
    manager.clear(100);
    assert(manager.tick(cfg, 110, nullptr) && manager.frame() == Frame{});
    manager.activate(cfg, cfg.active, 120);
    assert(manager.tick(cfg, 120, nullptr) && !(manager.frame() == Frame{}));
    puts("Playlist, opakování, rollover millis a změny snímku: OK");
}

static void playlistRestoreTest() {
    Config cfg;
    cfg.screenCount = 3;
    cfg.screens[1].id = 2;
    cfg.screens[2].id = 3;
    cfg.entryCount = 2;
    cfg.entries[0] = {1, 1};
    cfg.entries[1] = {2, 1};
    cfg.repeat = false;
    ScreenManager manager;
    manager.activate(cfg, 3, 0);
    assert(manager.startPlaylist(cfg, 10) && manager.active() == 1);
    manager.tick(cfg, 1010, nullptr);
    assert(manager.active() == 2);
    manager.stopPlaylist(cfg, 1100);
    assert(manager.active() == 3 && !manager.playlist.running());
    assert(manager.startPlaylist(cfg, 2000));
    manager.tick(cfg, 3000, nullptr);
    manager.tick(cfg, 4000, nullptr);
    assert(manager.active() == 3 && !manager.playlist.running());
    assert(manager.startPlaylist(cfg, 5000));
    manager.cancelPlaylist();
    manager.activate(cfg, 2, 5100);
    manager.stopPlaylist(cfg, 5200);
    assert(manager.active() == 2);
    cfg.playlistMode = PlaylistMode::Daily;
    cfg.scheduleCount = 1;
    cfg.schedule[0] = {1, 0, 10};
    assert(manager.startPlaylist(cfg, 6000));
    std::tm local{};
    manager.tick(cfg, 6000, &local);
    assert(manager.active() == 1);
    manager.stopPlaylist(cfg, 6100);
    assert(manager.active() == 2);
    puts("Navrat na puvodni obrazovku po zastaveni sekvence: OK");
}

static void singlePassTest() {
    ScreenConfig s;
    s.clock = false;
    s.singlePass = true;
    s.speed = 100;
    s.scale = 1;
    s.background = 0x123456;
    strcpy(s.text, "ABC");
    for (bool reverse : {false, true}) {
        s.reverseScroll = reverse;
        TextScreen text;
        const uint32_t start = UINT32_MAX - 1000;
        text.begin(s, start);
        Frame first, middle, end, background;
        background.clear(s.background);
        text.render(first);
        assert(first == background && text.isScrolling());
        text.update(start + 500, nullptr);
        text.render(middle);
        assert(middle == background);
        for (int i = 0; i < 10; ++i) text.stepSinglePass();
        text.render(middle);
        assert(!(middle == background));
        for (int i = 0; i < 500; ++i) text.stepSinglePass();
        text.render(end);
        Frame black;
        black.clear(0);
        assert(end == black && text.completedPasses() == 1 && !text.isScrolling());
        text.stepSinglePass();
        text.render(end);
        assert(end == black);
    }
    Config cfg;
    cfg.screens[0] = s;
    cfg.screens[0].id = cfg.active;
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    manager.setTransport(0, false, false, true);
    assert(manager.tick(cfg, 0, nullptr));
    assert(!manager.tick(cfg, 100000, nullptr)); // No ACK, no progress.
    uint32_t now = 100000;
    const int travel = Frame::width + FontManager::measure(s.text, 1, false);
    for (int i = 0; i < travel; ++i) {
        manager.setTransport(0, true, false, false);
        assert(!manager.tick(cfg, now, nullptr)); // ACK starts pacing.
        now += 10;
        assert(manager.tick(cfg, now, nullptr));
        manager.setTransport(0, true, true, true);
        assert(!manager.tick(cfg, now + 10000, nullptr)); // In-flight frame blocks progress.
    }
    Frame black;
    black.clear(0);
    assert(manager.frame() == black);
    manager.setTransport(0, true, false, false);
    assert(!manager.tick(cfg, now + 10, nullptr));
    assert(!manager.tick(cfg, now + 10000, nullptr));
    cfg.screens[0].nativeScroll = true;
    cfg.screens[0].background = 0;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.tick(cfg, 0, nullptr) && manager.nativeText() == &cfg.screens[0]);
    assert(!manager.tick(cfg, 100000, nullptr));
    manager.nativeRejected();
    assert(!manager.nativeText());
    manager.setTransport(0, true, false, false);
    assert(manager.tick(cfg, 100001, nullptr));
    s.speed = 0;
    TextScreen stationary;
    stationary.begin(s, 0);
    Frame frame, background;
    background.clear(s.background);
    stationary.render(frame);
    assert(!(frame == background) && !stationary.isScrolling());
    puts("Jednorazovy posun obema smery, pozadi a nulova rychlost: OK");
}

static void dailyAndTransitionTest() {
    Config cfg;
    cfg.playlistMode = PlaylistMode::Daily;
    cfg.transition = Transition::Fade;
    cfg.transitionMs = 600;
    cfg.scheduleCount = cfg.screenCount = 2;
    cfg.schedule[0] = {1, 420, 3600};
    cfg.schedule[1] = {2, 600, 3600};
    cfg.screens[0].clock = cfg.screens[1].clock = false;
    cfg.screens[0].background = 0xff0000;
    cfg.screens[1].background = 0x0000ff;
    cfg.screens[1].id = 2;
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.startPlaylist(cfg, 0));
    assert(manager.tick(cfg, 0, nullptr));
    assert(manager.playlist.index() == PlaylistManager::NoPosition);
    std::tm local{};
    local.tm_hour = 10;
    local.tm_min = 0;
    manager.tick(cfg, 120, &local);
    assert(manager.animating() && manager.active() == 2);
    assert(manager.tick(cfg, 420, &local));
    assert(manager.frame().rgb[0] == 127 && manager.frame().rgb[2] == 127);
    assert(manager.tick(cfg, 720, &local));
    assert(manager.frame().rgb[0] == 0 && manager.frame().rgb[2] == 255);
    local.tm_hour = 7;
    local.tm_min = 0;
    cfg.transition = Transition::Slide;
    manager.tick(cfg, 800, &local);
    assert(manager.active() == 1 && manager.animating());
    assert(manager.tick(cfg, 1100, &local));
    assert(manager.frame().rgb[2] == 255 && manager.frame().rgb[48 * 3] == 255);
    assert(manager.tick(cfg, 1400, &local));
    local.tm_hour = 10;
    cfg.transition = Transition::Wipe;
    manager.tick(cfg, 1500, &local);
    assert(manager.active() == 2 && manager.animating());
    assert(manager.tick(cfg, 1800, &local));
    assert(manager.frame().rgb[2] == 255 && manager.frame().rgb[48 * 3] == 255);
    assert(manager.tick(cfg, 2100, &local));
    local.tm_hour = 0;
    manager.tick(cfg, 2400, &local);
    assert(manager.active() == 1 && manager.animating() && manager.playlist.overrideIndex() == PlaylistManager::NoPosition);
    manager.playlist.stop();
    local.tm_hour = 7;
    manager.tick(cfg, 2700, &local);
    assert(manager.active() == 1);
    puts("Denní rozvrh, čekání na NTP, půlnoc a tři druhy přechodu: OK");
}

static void dailyWindowTest() {
    Config cfg;
    cfg.playlistMode = PlaylistMode::Daily;
    cfg.scheduleCount = 1;
    cfg.screenCount = 2;
    cfg.screens[1].id = 2;
    cfg.schedule[0] = {2, 1435, 1200};
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.startPlaylist(cfg, 0));
    std::tm time{};
    time.tm_hour = 23; time.tm_min = 54;
    manager.tick(cfg, 1, &time);
    assert(manager.active() == 1);
    time.tm_min = 55;
    manager.tick(cfg, 2, &time);
    assert(manager.active() == 2);
    time.tm_hour = 0; time.tm_min = 14; time.tm_sec = 59;
    manager.tick(cfg, 3, &time);
    assert(manager.active() == 2);
    time.tm_min = 15; time.tm_sec = 0;
    manager.tick(cfg, 4, &time);
    assert(manager.active() == 1 && manager.playlist.running());
    manager.stopPlaylist(cfg, 5);
    assert(!manager.playlist.running() && manager.active() == 1);
    puts("Denní událost od–do, půlnoc a návrat na původní obrazovku: OK");
}

static void scrollTest() {
    Config cfg;
    auto& screen = cfg.screens[0];
    screen.clock = false;
    screen.font = ScreenFont::Bold;
    screen.scale = 1;
    screen.scroll = true;
    strcpy(screen.text, "ABC");
    for (unsigned speed : {0, 1, 16, 40, 60, 120}) {
        screen.speed = speed;
        TextScreen text;
        const uint32_t start = UINT32_MAX - 500;
        text.begin(screen, start);
        assert(text.isScrolling() == (speed > 0));
        // Simulate slow BLE and irregular render intervals, including millis rollover.
        for (uint32_t elapsed : {130u, 430u, 910u, 1500u, 2000u}) {
            text.update(start + elapsed, nullptr);
            Frame actual, expected;
            text.render(actual);
            expected.clear(screen.background);
            const int x = -int((elapsed * speed / 1000) % Frame::width);
            FontManager::draw(expected, screen.text, x, 3, 1, screen.color, true);
            FontManager::draw(expected, screen.text, x + Frame::width, 3, 1, screen.color, true);
            assert(actual == expected);
        }
    }
    assert(FontManager::measure("1", 1, true) == 6);
    screen.speed = 16;
    screen.nativeScroll = true;
    screen.background = 0;
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.tick(cfg, 0, nullptr) && manager.nativeText() == &screen);
    screen.background = 0x123456;
    manager.activate(cfg, cfg.active, 100);
    assert(manager.tick(cfg, 100, nullptr) && !manager.nativeText());
    const auto& pixel = manager.frame().rgb;
    assert(pixel[0] == 0x12 && pixel[1] == 0x34 && pixel[2] == 0x56);
    puts("Posun podle času 0–120 px/s při nepravidelném vykreslení a přetečení millis: OK");
}

static void effectsTest() {
    ScreenConfig s;
    s.clock = false;
    strcpy(s.text, "ABC");
    s.scale = 1;
    s.scroll = true;
    s.speed = 10;
    s.pauseMs = 1000;
    s.reverseScroll = true;
    s.color = 0xff0000;
    s.effectColor = 0x0000ff;
    s.textEffect = TextEffect::Gradient;
    assert(TextStyle::color(s, 0, 3) == 0xff0000);
    assert(TextStyle::color(s, 1, 3) == 0x7f007f);
    assert(TextStyle::color(s, 2, 3) == 0x0000ff);
    s.textEffect = TextEffect::None;
    TextScreen text;
    text.begin(s, 0);
    Frame before, paused, moved, expected;
    text.render(before);
    text.update(1000, nullptr);
    text.render(paused);
    assert(before == paused);
    text.update(1100, nullptr);
    text.render(moved);
    FontManager::draw(expected, s.text, 1, 3, 1, s.color);
    FontManager::draw(expected, s.text, -95, 3, 1, s.color);
    assert(moved == expected && !(moved == before));
    s.textEffect = TextEffect::Rainbow;
    assert(TextStyle::color(s, 0, 3) == 0xff0000);
    assert(TextStyle::color(s, 1, 3) != TextStyle::color(s, 2, 3));
    puts("Barevné efekty, směr a pauza posunu: OK");
}

static void backupTest() {
    Config original, restored;
    original.screens[0].clock = false;
    strcpy(original.screens[0].text, "RadioCaffe");
    original.screens[0].lowercase = true;
    original.screens[0].textEffect = TextEffect::Gradient;
    original.screens[0].reverseScroll = true;
    original.screens[0].pauseMs = 1200;
    JsonDocument doc;
    ConfigManager::backupTo(doc.to<JsonObject>(), original);
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.screens[0].lowercase && restored.screens[0].reverseScroll);
    assert(restored.screens[0].textEffect == TextEffect::Gradient && restored.screens[0].pauseMs == 1200);
    doc["schema"] = 99;
    assert(!ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    original.screenCount = MaxScreens;
    original.nextId = MaxScreens + 1;
    for (size_t i = 0; i < MaxScreens; ++i) {
        auto& screen = original.screens[i];
        screen = {};
        screen.id = i + 1;
        screen.clock = false;
        snprintf(screen.name, sizeof(screen.name), "Text %u", unsigned(i + 1));
        memset(screen.text, 'A' + i, sizeof(screen.text) - 1);
    }
    doc.clear();
    ConfigManager::backupTo(doc.to<JsonObject>(), original);
    printf("Velikost zálohy 12 dlouhých textů: %u B\n", unsigned(measureJson(doc)));
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.screenCount == 12 && restored.screens[11].id == 12);
    assert(!strcmp(restored.screens[11].text, original.screens[11].text));
    // The full configuration must fit the NVS format even with escaped JSON text.
    for (size_t i = 0; i < MaxScreens; ++i) {
        memset(original.screens[i].text, '"', sizeof(original.screens[i].text) - 1);
        memset(original.screens[i].name, '"', sizeof(original.screens[i].name) - 1);
    }
    original.entryCount = original.scheduleCount = MaxEntries;
    for (size_t i = 0; i < MaxEntries; ++i) {
        original.entries[i] = {1, 3600};
        original.schedule[i] = {1, uint16_t(i), 60};
    }
    doc.clear();
    ConfigManager::backupTo(doc.to<JsonObject>(), original);
    const size_t packedSize = measureMsgPack(doc);
    printf("Velikost binární konfigurace 12 obrazovek: %u B\n", unsigned(packedSize));
    assert(packedSize <= MaxStoredConfigBytes);
    for (size_t i = 0; i < MaxScreens; ++i) {
        original.screens[i].composite = true;
        memset(original.screens[i].station, 'A', sizeof(original.screens[i].station) - 1);
    }
    doc.clear();
    ConfigManager::backupTo(doc.to<JsonObject>(), original);
    static uint8_t packed[MaxStoredConfigBytes];
    assert(ConfigStorage::transform(doc, true));
    const size_t compactSize = measureMsgPack(doc);
    assert(compactSize <= MaxStoredConfigBytes);
    assert(serializeMsgPack(doc, packed, sizeof(packed)) == compactSize);
    doc.clear();
    assert(!deserializeMsgPack(doc, packed, compactSize));
    assert(ConfigStorage::transform(doc, false));
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.screenCount == 12 && restored.screens[11].composite);
    assert(!strcmp(restored.screens[11].station, original.screens[11].station));
    printf("Velikost úsporné konfigurace 12 kombinovaných obrazovek: %u B\n", unsigned(compactSize));
    for (size_t i = 0; i < MaxScreens; ++i) original.screens[i].composite = false;
    doc.clear();
    ConfigManager::backupTo(doc.to<JsonObject>(), original);

    assert(serializeMsgPack(doc, packed, sizeof(packed)) == packedSize);
    doc.clear();
    assert(!deserializeMsgPack(doc, packed, packedSize));
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.screenCount == 12 && !strcmp(restored.screens[11].text, original.screens[11].text));
    auto extra = doc["screens"].as<JsonArray>().add<JsonObject>();
    extra["id"] = 13;
    assert(!ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    puts("Export a obnova konfigurace, odmítnutí neznámé verze: OK");
}

static void combinedTest() {
    ScheduleEntry events[] = {{2, 1439, 120}, {3, 0, 20}};
    PlaylistManager p;
    assert(p.start(2, 0));
    assert(!p.selectCombined(events, 2, -1, 200));
    assert(p.selectCombined(events, 2, 86370, 500) && p.overrideIndex() == 0);
    assert(!p.advance(2, true, 1, 1000));
    assert(p.selectCombined(events, 2, 5, 2000) && p.overrideIndex() == 1);
    assert(p.selectCombined(events, 2, 25, 3000) && p.overrideIndex() == 0);
    assert(p.selectCombined(events, 2, 60, 90000) && p.overrideIndex() == PlaylistManager::NoPosition);
    assert(!p.advance(2, true, 1, 90499));
    assert(p.advance(2, false, 1, 90500, true) && p.index() == 1);
    assert(!p.advance(2, false, 1, 91500, true) && p.running());
    puts("Kombinovaný rozvrh, překryvy, půlnoc a pozastavení sekvence: OK");
}

static void combinedDisplayTest() {
    Config cfg;
    cfg.playlistMode = PlaylistMode::Combined;
    cfg.repeat = true;
    cfg.screenCount = 4;
    for (unsigned i = 0; i < cfg.screenCount; ++i) cfg.screens[i].id = i + 1;
    cfg.entryCount = 2;
    cfg.entries[0] = {2, 10};
    cfg.entries[1] = {3, 30};
    cfg.scheduleCount = 1;
    cfg.schedule[0] = {4, 0, 60};
    ScreenManager manager;
    manager.activate(cfg, cfg.active, 0);
    assert(manager.startPlaylist(cfg, 0) && manager.active() == 2);
    std::tm time{};
    time.tm_hour = 23; time.tm_min = 59;
    manager.tick(cfg, 0, &time);
    manager.tick(cfg, 10000, &time);
    assert(manager.active() == 3);
    time.tm_hour = 0; time.tm_min = 0;
    manager.tick(cfg, 20000, &time);
    assert(manager.active() == 4);
    time.tm_min = 1;
    manager.tick(cfg, 80000, &time);
    assert(manager.active() == 3);
    manager.tick(cfg, 100000, &time);
    assert(manager.active() == 2);
    manager.stopPlaylist(cfg, 100001);
    assert(manager.active() == 1);
    cfg.scheduleCount = 0;
    assert(manager.startPlaylist(cfg, 100002));
    manager.tick(cfg, 110002, nullptr);
    assert(manager.active() == 3);
    puts("Kombinovaný režim obnovuje intervalovou sekvenci a funguje bez časových událostí: OK");
}

static void displayScheduleTest() {
    Config cfg;
    cfg.displaySchedule = true;
    cfg.displayOffFrom = 22 * 60;
    cfg.displayOffTo = 7 * 60;
    std::tm time{};
    assert(!ScreenManager::scheduledOff(cfg, nullptr));
    time.tm_hour = 21; time.tm_min = 59;
    assert(!ScreenManager::scheduledOff(cfg, &time));
    time.tm_hour = 22; time.tm_min = 0;
    assert(ScreenManager::scheduledOff(cfg, &time));
    time.tm_hour = 6; time.tm_min = 59;
    assert(ScreenManager::scheduledOff(cfg, &time));
    time.tm_hour = 7; time.tm_min = 0;
    assert(!ScreenManager::scheduledOff(cfg, &time));
    cfg.displayOffFrom = 60; cfg.displayOffTo = 120;
    time.tm_hour = 1;
    assert(ScreenManager::scheduledOff(cfg, &time));
    time.tm_hour = 2;
    assert(!ScreenManager::scheduledOff(cfg, &time));
    JsonDocument doc;
    ConfigManager::settingsTo(doc.to<JsonObject>(), cfg);
    Config restored;
    assert(ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.displaySchedule && restored.displayOffFrom == 60 && restored.displayOffTo == 120);
    doc["displayOffTo"] = 60;
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), restored));
    doc["displayOffTo"] = 1440;
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), restored));
    cfg.playlistMode = PlaylistMode::Interval;
    cfg.screenCount = 2; cfg.screens[1].id = 2;
    cfg.entryCount = 2; cfg.entries[0] = {1, 10}; cfg.entries[1] = {2, 10};
    ScreenManager manager;
    manager.activate(cfg, 1, 0);
    assert(manager.startPlaylist(cfg, 0));
    manager.tick(cfg, 4000, nullptr);
    manager.setScheduledOff(true, 4000);
    manager.tick(cfg, 64000, nullptr);
    assert(manager.active() == 1);
    manager.setScheduledOff(false, 64000);
    manager.tick(cfg, 69999, nullptr);
    assert(manager.active() == 1);
    manager.tick(cfg, 70000, nullptr);
    assert(manager.active() == 2);
    puts("Plán vypnutí, půlnoc, validace a pozastavení sekvence: OK");
}

static void timeScreensTest() {
    ScreenConfig timer;
    timer.id = 2; timer.clock = false; timer.timer = true; timer.timerSeconds = 60;
    TimeControls controls;
    using Action = TimeControls::Action;
    auto& state = controls.get(timer, UINT32_MAX - 500);
    assert(!state.running && state.limitMs == 60000);
    controls.control(timer, Action::Start, UINT32_MAX - 500);
    controls.tick(499);
    assert(state.elapsedMs == 1000 && state.running);
    controls.control(timer, Action::Pause, 1499);
    assert(state.elapsedMs == 2000 && !state.running);
    controls.tick(9000);
    controls.control(timer, Action::Start, 9000);
    controls.tick(67000);
    assert(state.elapsedMs == 60000 && !state.running);
    controls.control(timer, Action::Reset, 67001);
    assert(state.elapsedMs == 0 && !state.running);
    ScreenConfig watch;
    watch.id = 3; watch.clock = false; watch.stopwatch = true;
    controls.control(watch, Action::Start, 70000);
    controls.tick(72500);
    assert(controls.get(watch, 72500).elapsedMs == 2500);
    timer.timerFixed = true; timer.timerMinute = 0;
    TimeScreen screen(controls);
    screen.begin(timer, 0);
    std::tm local{}; local.tm_hour = 23; local.tm_min = 59; local.tm_sec = 59;
    screen.update(0, &local);
    Frame actual, expected;
    screen.render(actual);
    std::tm value{}; value.tm_sec = 1;
    ClockScreen::draw(expected, &value, timer);
    assert(actual == expected);
    screen.update(0, nullptr);
    screen.render(actual);
    ClockScreen::draw(expected, nullptr, timer);
    assert(actual == expected);
    local.tm_hour = 0; local.tm_min = 0; local.tm_sec = 0;
    screen.update(0, &local);
    screen.render(actual);
    value.tm_sec = 0;
    ClockScreen::draw(expected, &value, timer);
    assert(actual == expected);
    JsonDocument doc;
    ConfigManager::screenTo(doc.to<JsonObject>(), timer);
    ScreenConfig restored;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.timer && restored.timerFixed && restored.timerMinute == 0 && restored.timerSeconds == 60);
    doc["timerSeconds"] = 359999;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored) && restored.timerSeconds == 359999);
    doc["timerSeconds"] = 360000;
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored));
    doc.clear();
    strcpy(timer.timerDate, "2027-01-01");
    timer.timerMinute = 720; timer.timerSecond = 10;
    local.tm_year = 127; local.tm_mon = 0; local.tm_mday = 1;
    local.tm_hour = 12; local.tm_min = 0; local.tm_sec = 0; local.tm_isdst = -1;
    screen.begin(timer, 0); screen.update(0, &local); screen.render(actual);
    value.tm_sec = 10;
    ClockScreen::draw(expected, &value, timer);
    assert(actual == expected);
    strcpy(timer.timerDate, "2099-12-31");
    screen.update(0, &local); screen.render(actual);
    value.tm_hour = 99; value.tm_min = 59; value.tm_sec = 59;
    ClockScreen::draw(expected, &value, timer);
    assert(actual == expected);
    strcpy(timer.timerDate, "2026-02-29");
    ConfigManager::screenTo(doc.to<JsonObject>(), timer);
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored));
    strcpy(timer.timerDate, "2028-02-29");
    doc.clear();
    ConfigManager::screenTo(doc.to<JsonObject>(), timer);
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored));
    doc.clear();
    ConfigManager::screenTo(doc.to<JsonObject>(), watch);
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), restored) && restored.stopwatch && !restored.timer);
    puts("Časovač, stopky, ovládání, půlnoc a přetečení millis: OK");
}

static void lowercaseTest() {
    Frame mixed, upper, accented, accentUpper;
    FontManager::draw(mixed, "RadioCaffe", 0, 3, 1, 0xffffff, false, true);
    FontManager::draw(upper, "RADIOCAFFE", 0, 3, 1, 0xffffff);
    assert(!(mixed == upper));
    FontManager::draw(accented, "čůř", 0, 3, 1, 0xffffff, false, true);
    FontManager::draw(accentUpper, "ČŮŘ", 0, 3, 1, 0xffffff, false, true);
    assert(!(accented == accentUpper));
}

static void nativeTextTest() {
    ScreenConfig s;
    s.clock = false;
    s.font = ScreenFont::Classic;
    s.scale = 1;
    s.speed = 120;
    s.color = 0x123456;
    s.background = 0xabcdef;
    strcpy(s.text, "AČ");
    Frame scratch;
    uint8_t bytes[256]{};
    assert(NativeText::capacity(s) == 69);
    assert(!NativeText::encode(s, scratch, bytes, 68));
    const size_t size = NativeText::encode(s, scratch, bytes, sizeof(bytes));
    assert(size == 69 && IPixelProtocol::read16(bytes) == size);
    assert(bytes[2] == 0 && bytes[3] == 1 && bytes[14] == 0);
    assert(bytes[15] == 2 && bytes[16] == 0 && bytes[19] == 1 && bytes[20] == 100);
    assert(bytes[21] == 1 && bytes[22] == 0x12 && bytes[24] == 0x56);
    assert(bytes[25] == 1 && bytes[26] == 0xab && bytes[28] == 0xef);
    assert(bytes[29] == 0 && bytes[33 + 5] == 0x0e);
    const uint32_t crc = uint32_t(bytes[9]) | uint32_t(bytes[10]) << 8 |
        uint32_t(bytes[11]) << 16 | uint32_t(bytes[12]) << 24;
    assert(crc == IPixelProtocol::crc32(bytes + 15, size - 15));
    s.scale = 2;
    assert(NativeText::capacity(s) == 101);
    assert(NativeText::encode(s, scratch, bytes, sizeof(bytes)) == 101 && bytes[29] == 1);
    s.scale = 1;
    strcpy(s.text, "RadioCaffe");
    const size_t mixedSize = NativeText::encode(s, scratch, bytes, sizeof(bytes));
    assert(mixedSize > 0);
    const uint32_t mixedCrc = IPixelProtocol::crc32(bytes + 15, mixedSize - 15);
    s.lowercase = true;
    assert(NativeText::encode(s, scratch, bytes, sizeof(bytes)) == mixedSize);
    assert(mixedCrc != IPixelProtocol::crc32(bytes + 15, mixedSize - 15));
    static uint8_t padded[12 * 1024];
    s.singlePass = s.nativeScroll = true;
    const size_t paddedSize = NativeText::capacity(s);
    assert(paddedSize > mixedSize && paddedSize <= sizeof(padded));
    assert(NativeText::encode(s, scratch, padded, sizeof(padded)) == paddedSize);
    const size_t count = padded[15] | size_t(padded[16]) << 8;
    assert(count == 10 + 256);
    for (size_t i = 29 + 10 * 20; i < paddedSize; i += 20)
        for (size_t b = 4; b < 20; ++b) assert(padded[i + b] == 0);
    s.reverseScroll = true;
    assert(NativeText::encode(s, scratch, padded, sizeof(padded)) == paddedSize);
    for (size_t b = 4; b < 20; ++b) assert(padded[29 + b] == 0);
    const uint32_t paddedCrc = uint32_t(padded[9]) | uint32_t(padded[10]) << 8 |
        uint32_t(padded[11]) << 16 | uint32_t(padded[12]) << 24;
    assert(paddedCrc == IPixelProtocol::crc32(padded + 15, paddedSize - 15));
    // Explicit spaces remain blank glyphs, including at the end of the text.
    s.reverseScroll = false;
    s.singlePass = false;
    s.nativeGap = false;
    strcpy(s.text, "A  B ");
    const size_t spacesSize = NativeText::encode(s, scratch, padded, sizeof(padded));
    assert(spacesSize == 29 + 5 * 20 && padded[15] == 5);
    for (size_t glyph : {size_t(1), size_t(2), size_t(4)})
        for (size_t b = 4; b < 20; ++b) assert(padded[29 + glyph * 20 + b] == 0);
    struct StreamCheck { const uint8_t* expected; size_t remaining; } check{padded, spacesSize};
    const auto compare = [](void* context, const uint8_t* data, size_t count) {
        auto& c = *static_cast<StreamCheck*>(context);
        if (count > c.remaining || memcmp(c.expected, data, count)) return false;
        c.expected += count;
        c.remaining -= count;
        return true;
    };
    assert(NativeText::stream(s, scratch, compare, &check) && !check.remaining);
    const auto reject = [](void*, const uint8_t*, size_t) { return false; };
    assert(!NativeText::stream(s, scratch, reject, nullptr));
    s.nativeGap = true;
    assert(NativeText::capacity(s) > spacesSize);
    s.scale = 2;
    memset(s.text, 'A', 240);
    s.text[240] = 0;
    assert(NativeText::capacity(s) <= sizeof(padded));
    assert(NativeText::encode(s, scratch, padded, sizeof(padded)) == NativeText::capacity(s));
    puts("Nativní posun, UTF-8, bitmapy, barvy a CRC: OK");
}

static void validationTest() {
    Config cfg;
    JsonDocument doc;
    ConfigManager::settingsTo(doc.to<JsonObject>(), cfg);
    assert(ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["tz"] = "UTC0";
    assert(ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["tz"] = "CET-1CEST,M13.5.0/2,M10.5.0/3";
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["tz"] = "Europe/Prague";
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["tz"] = "UTC0";
    doc["brightness"] = 101;
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["brightness"] = 100;
    doc["active"] = 423;
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));
    doc["active"] = 1;
    doc["hostname"] = "-gateway";
    assert(!ConfigManager::settingsFrom(doc.as<JsonObjectConst>(), cfg));

    const char* text = R"({"type":"text","name":"Text","color":16777215,"background":0,"text":"Příliš žluťoučký kůň","scale":2,"align":2,"speed":15,"scroll":false,"autoScroll":true})";
    assert(!deserializeJson(doc, text));
    ScreenConfig screen;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && !screen.clock);
    doc["speed"] = 120;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && screen.speed == 120);
    doc["speed"] = 0;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && screen.speed == 0);
    doc["singlePass"] = true;
    doc["nativeScroll"] = true;
    doc["background"] = 0x123456;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && screen.singlePass &&
           screen.nativeScroll && screen.background == 0);
    doc["singlePass"] = "true";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    doc.remove("singlePass");
    doc["background"] = 0;
    doc["nativeScroll"] = true;
    doc["lowercase"] = true;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && screen.nativeScroll);
    assert(screen.lowercase);
    doc["background"] = 0x123456;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen) && screen.background == 0);
    doc["background"] = 0;
    doc["nativeScroll"] = "true";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    doc.remove("nativeScroll");
    doc["speed"] = 121;
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    doc["speed"] = "15";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    doc["speed"] = 15;
    doc["align"] = -1;
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));

    assert(!deserializeJson(doc, R"({"repeat":true,"entries":[{"id":1,"seconds":10},{"id":1,"seconds":1}]})"));
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg) && cfg.entryCount == 2);
    doc["entries"][1]["id"] = 2;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    doc["entries"][1]["id"] = 1;
    doc["entries"][1]["seconds"] = 0;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    assert(!deserializeJson(doc, R"({"type":"clock","name":"Hodiny","color":123,"background":0,"blink":true})"));
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    assert(screen.font == ScreenFont::Segment && screen.colonColor == ScreenConfig::InheritColor);
    doc["font"] = "bitmap";
    doc["colonColor"] = 0;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    assert(screen.font == ScreenFont::Bitmap && screen.colonColor == 0);
    ConfigManager::screenTo(doc.to<JsonObject>(), screen);
    assert(doc["font"] == "bitmap" && doc["colonColor"] == 0);
    doc["colonColor"] = -1;
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    doc["colonColor"] = nullptr;
    doc["font"] = "bold";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), screen));
    assert(!deserializeJson(doc, R"({"repeat":true,"entries":[{"id":1,"seconds":10}],"mode":"daily","transition":"fade","transitionMs":700,"scheduleAutostart":true,"schedule":[{"id":1,"minute":720},{"id":1,"minute":0}]})"));
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    assert(cfg.scheduleCount == 2 && cfg.schedule[0].minute == 0 && cfg.schedule[1].minute == 720);
    assert(cfg.schedule[0].seconds == 43200 && cfg.schedule[1].seconds == 43200);
    assert(cfg.playlistMode == PlaylistMode::Daily && cfg.transition == Transition::Fade &&
           cfg.transitionMs == 700 && cfg.scheduleAutostart);
    doc["schedule"][1]["minute"] = 720;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    doc["schedule"][1]["minute"] = 1440;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    assert(!deserializeJson(doc, R"({"mode":"combined","repeat":true,"entries":[{"id":1,"seconds":10}],"schedule":[{"id":1,"minute":420,"seconds":86400}]})"));
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    assert(cfg.playlistMode == PlaylistMode::Combined && cfg.schedule[0].seconds == 86400);
    doc["schedule"][0]["seconds"] = 86401;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    doc["schedule"][0].remove("seconds");
    doc["schedule"][0]["endMinute"] = 30;
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    assert(cfg.schedule[0].seconds == 63000);
    JsonDocument encoded;
    ConfigManager::playlistTo(encoded.to<JsonObject>(), cfg);
    assert(encoded["schedule"][0]["endMinute"] == 30);
    doc["schedule"][0].remove("endMinute");
    doc["schedule"][0]["endSecond"] = 25210;
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg) && cfg.schedule[0].seconds == 60);
    doc["schedule"][0].remove("endSecond");
    doc["schedule"][0]["seconds"] = 61;
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg) && cfg.schedule[0].seconds == 120);
    doc["schedule"][0].remove("seconds");
    doc["schedule"][0]["endMinute"] = 1440;
    assert(!ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg));
    doc["schedule"][0]["endMinute"] = 420;
    assert(ConfigManager::playlistFrom(doc.as<JsonObjectConst>(), cfg) && cfg.schedule[0].seconds == 86400);
    assert(ConfigManager::macValid("AB:12:34:56:78:9f"));
    assert(!ConfigManager::macValid("AB;12:34:56:78:9f"));
    puts("Validátory API: nastavení, POSIX TZ, obrazovky, playlist a MAC: OK");
}

static void notificationTest() {
    NotificationSettings defaults;
    NotificationMessage message;
    JsonDocument doc;
    assert(!deserializeJson(doc, R"({"message":"Teplota","duration":25,"color":16711680,"scroll":true,"font":"bold"})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.durationMs == 25000 && message.screen.color == 0xff0000 &&
           message.screen.scroll && message.screen.font == ScreenFont::Bold);
    doc["singlePass"] = true;
    doc["nativeScroll"] = true;
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.screen.nativeGap && !message.screen.singlePass);
    assert(NativeText::capacity(message.screen) > 500);
    doc["nativeScroll"] = false;
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.screen.singlePass && !message.screen.nativeGap);
    doc["passes"] = 2;
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    doc.remove("singlePass"); doc.remove("nativeScroll"); doc.remove("passes");
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    doc["duration"] = 0;
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    doc["duration"] = 1;
    doc["color"] = -1;
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(!deserializeJson(doc, R"({"message":"Test"})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.durationMs == 10000);
    assert(message.screen.lowercase && message.screen.autoScroll && !message.screen.nativeScroll);
    assert(!deserializeJson(doc, R"({"message":"Test","scale":2,"lowercase":false,"autoScroll":false,"nativeScroll":true,"reverseScroll":true,"pauseMs":0,"textEffect":"gradient","effectColor":65280,"background":123})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.screen.scale == 2 && !message.screen.lowercase && !message.screen.autoScroll &&
           message.screen.nativeScroll && message.screen.reverseScroll && message.screen.background == 0 &&
           message.screen.effectColor == 65280 && message.screen.textEffect == TextEffect::Gradient);
    doc["pauseMs"] = 5001;
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    doc["pauseMs"] = 0; doc["textEffect"] = "invalid";
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    doc["textEffect"] = "rainbow"; doc["scroll"] = true;
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    ScreenManager nativeScreen;
    Config nativeConfig;
    nativeScreen.activate(nativeConfig, 1, 0);
    nativeScreen.notify(message, 1);
    assert(nativeScreen.nativeText() && nativeScreen.nativeText()->reverseScroll);
    Config cfg;
    cfg.notifications.duration = 25;
    cfg.notifications.scale = 2; cfg.notifications.autoScroll = false; cfg.notifications.singlePass = true;
    cfg.notifications.reverseScroll = true; cfg.notifications.pauseMs = 321;
    cfg.notifications.textEffect = TextEffect::Rainbow;
    ConfigManager::backupTo(doc.to<JsonObject>(), cfg);
    Config restored;
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), restored));
    assert(restored.notifications.singlePass && restored.notifications.duration == 25 && restored.notifications.scale == 2 &&
           !restored.notifications.autoScroll && restored.notifications.reverseScroll &&
           restored.notifications.pauseMs == 321 && restored.notifications.textEffect == TextEffect::Rainbow);
    ConfigManager::backupTo(doc.to<JsonObject>(), restored);
    assert(doc["notifications"]["duration"] == 25);
    doc["notifications"].remove("endMode");
    doc["notifications"].remove("passes");
    Config oldConfig;
    assert(ConfigManager::backupFrom(doc.as<JsonObjectConst>(), oldConfig));
    assert(!oldConfig.notifications.endOnPasses && oldConfig.notifications.passes == 1);
    assert(!deserializeJson(doc, R"({"message":"Test"})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    ScreenManager screens;
    screens.activate(cfg, 1, 0);
    screens.tick(cfg, 0, nullptr);
    const Frame original = screens.frame();
    screens.notify(message, 100);
    screens.tick(cfg, 100, nullptr);
    assert(screens.active() == 1 && !(screens.frame() == original));
    screens.tick(cfg, 10100, nullptr);
    assert(screens.frame() == original);
    screens.clear(10200);
    screens.tick(cfg, 10200, nullptr);
    const Frame blank = screens.frame();
    screens.notify(message, 10300);
    screens.tick(cfg, 10300, nullptr);
    screens.tick(cfg, 20300, nullptr);
    assert(screens.frame() == blank);
    assert(!deserializeJson(doc, R"({"message":"Test","scroll":true,"speed":100,"passes":2,"nativeScroll":true})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(message.endOnPasses && message.passes == 2);
    ScreenManager passScreen;
    passScreen.activate(cfg, 1, 0);
    passScreen.tick(cfg, 0, nullptr);
    const Frame before = passScreen.frame();
    passScreen.notify(message, 100);
    assert(passScreen.nativeText() && passScreen.nativeText()->nativeScroll);
    passScreen.tick(cfg, 2020, nullptr);
    assert(!(passScreen.frame() == before));
    passScreen.tick(cfg, 5000, nullptr);
    assert(!(passScreen.frame() == before));
    passScreen.nativeConfirmed(false, false, 5000);
    assert(passScreen.nativeText());
    passScreen.nativeConfirmed(true, true, 5000);
    passScreen.tick(cfg, 6919, nullptr);
    assert(!(passScreen.frame() == before));
    passScreen.tick(cfg, 6920, nullptr);
    assert(passScreen.frame() == before);
    message.screen.background = 0x101010;
    passScreen.notify(message, 7000);
    assert(!passScreen.nativeText());
    passScreen.tick(cfg, 7000, nullptr);
    passScreen.tick(cfg, 8920, nullptr);
    assert(passScreen.frame() == before);
    doc["passes"] = 0;
    assert(!NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    assert(!deserializeJson(doc, R"({"message":"Test","passes":1,"speed":0,"duration":2})"));
    assert(NotificationData::messageFrom(doc.as<JsonObjectConst>(), defaults, message));
    passScreen.notify(message, 3000);
    passScreen.tick(cfg, 3000, nullptr);
    passScreen.tick(cfg, 5000, nullptr);
    assert(passScreen.frame() == before);
    puts("Notifikace: validace, průchody, záloha a návrat: OK");
}

static void weatherFallbackTest() {
    Config cfg;
    cfg.screenCount = 2;
    cfg.screens[1].id = 2;
    cfg.screens[1].clock = false;
    cfg.screens[1].weather = true;
    strcpy(cfg.screens[1].station, "0565");
    WeatherFallback fallback;
    constexpr uint32_t limit = WeatherFallback::Timeout;
    auto d = fallback.select(cfg, 2, "0565", false, 0, 100);
    assert(!d.clock && !d.off);
    d = fallback.select(cfg, 2, "0565", false, 0, 100 + limit);
    assert(d.clock == &cfg.screens[0] && !d.off);
    d = fallback.select(cfg, 2, "0565", true, 0, 101 + limit);
    assert(!d.clock && !d.off);
    cfg.screens[0].clock = false;
    d = fallback.select(cfg, 2, "0565", false, 0, 101 + 2 * limit);
    assert(!d.clock && d.off);
    d = fallback.select(cfg, 2, "other", true, 0, 102 + 2 * limit);
    assert(d.off);
    d = fallback.select(cfg, 2, "0565", true, 0, 103 + 2 * limit);
    assert(!d.clock && !d.off);
    cfg.screens[0].clock = true;
    cfg.entryCount = 2;
    cfg.entries[0] = {2, 10};
    cfg.entries[1] = {1, 10};
    ScreenManager screens;
    screens.activate(cfg, 2, 100);
    screens.playlist.start(2, 100);
    screens.weatherFallback(&cfg.screens[0], false, 200);
    screens.tick(cfg, 20200, nullptr);
    assert(screens.active() == 2);
    screens.weatherFallback(nullptr, false, 20200);
    screens.tick(cfg, 21000, nullptr);
    assert(screens.active() == 2);
    screens.tick(cfg, 30100, nullptr);
    assert(screens.active() == 1);
    puts("WXMET: náhradní hodiny, zhasnutí a obnova: OK");
}

static void weatherTest() {
    assert(!WeatherPolicy::enoughMemory(7 * 1024, 6 * 1024));
    assert(!WeatherPolicy::enoughMemory(12 * 1024, 3 * 1024));
    assert(WeatherPolicy::enoughMemory(10 * 1024, 6 * 1024));
    assert(WeatherPolicy::nextRetry(30000) == 60000);
    assert(WeatherPolicy::nextRetry(480000) == 600000);
    JsonDocument doc;
    WeatherReading reading;
    assert(!deserializeJson(doc, R"({"temperature":-3.4,"humidity":62,"pressure":1018.7})"));
    assert(WeatherData::parse(doc.as<JsonObjectConst>(), reading));
    assert(reading.present[0] && reading.present[1] && reading.present[2]);
    assert(reading.temperature < -3.3f && reading.pressure > 1018);
    doc["humidity"] = 101;
    assert(!WeatherData::parse(doc.as<JsonObjectConst>(), reading));
    doc["humidity"] = nullptr;
    assert(WeatherData::parse(doc.as<JsonObjectConst>(), reading) && !reading.present[1]);
    assert(!deserializeJson(doc, R"({"type":"weather","name":"WX","color":0,"background":123,"station":"0565","valueColors":[1,2,3],"labelColors":[4,5,6],"lineColor":7})"));
    ScreenConfig cfg;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), cfg) && cfg.weather && !cfg.clock);
    assert(!strcmp(cfg.station, "0565") && cfg.valueColors[2] == 3 && cfg.labelColors[1] == 5);
    ConfigManager::screenTo(doc.to<JsonObject>(), cfg);
    ScreenConfig copy;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), copy) && copy.weather);
    doc["station"] = "../bad";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), copy));
    Frame frame;
    WeatherScreen::draw(frame, cfg, reading);
    auto pixel = [&](int x, int y) { const size_t p = (y * Frame::width + x) * 3;
        return (unsigned(frame.rgb[p]) << 16) | (unsigned(frame.rgb[p+1]) << 8) | frame.rgb[p+2]; };
    assert(pixel(31, 2) == 7 && pixel(63, 13) == 7 && pixel(31, 0) == 123);
    assert(cfg.showLines);
    cfg.showLines = false;
    WeatherScreen::draw(frame, cfg, reading);
    assert(pixel(31, 2) == 123 && pixel(63, 13) == 123);
    WeatherReading cold = reading;
    cold.present[0] = true;
    cold.temperature = -20.5f;
    Frame rounded, expected;
    WeatherScreen::draw(rounded, cfg, cold);
    cold.temperature = -21;
    WeatherScreen::draw(expected, cfg, cold);
    assert(rounded == expected);
    cold.temperature = -20;
    WeatherScreen::draw(expected, cfg, cold);
    assert(!(rounded == expected));
    WeatherReading decimal{};
    decimal.present[0] = true;
    decimal.temperature = 6.6f;
    WeatherScreen::draw(frame, cfg, decimal);
    assert(pixel(12, 15) == cfg.valueColors[0] && pixel(15, 15) == cfg.valueColors[0] &&
           pixel(19, 15) == cfg.valueColors[0]);
    assert(pixel(13, 15) == cfg.background && pixel(14, 15) == cfg.background &&
           pixel(17, 15) == cfg.background && pixel(18, 15) == cfg.background);
    ConfigManager::screenTo(doc.to<JsonObject>(), cfg);
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), copy) && !copy.showLines);
    doc["showLines"] = "false";
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), copy));
    puts("WXMET: validace, konfigurace a framebuffer: OK");
}

static void compositeScreenTest() {
    JsonDocument doc;
    assert(!deserializeJson(doc, R"({"type":"composite","name":"Přehled","color":16711680,"background":0,"clockColor":65280,"station":"0565","valueColors":[255,65535,16777215],"font":"classic","text":"A","scale":1,"align":0,"speed":120,"scroll":true,"autoScroll":true,"nativeScroll":true,"lowercase":true})"));
    ScreenConfig settings;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), settings));
    assert(settings.composite && !settings.nativeScroll && settings.scale == 1);
    settings.showLines = true;
    settings.lineColor = 0x123456;
    ConfigManager::screenTo(doc.to<JsonObject>(), settings);
    ScreenConfig copy;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), copy) && copy.composite && copy.clockColor == 65280);
    WeatherReading reading{};
    reading.present[0] = reading.present[1] = reading.present[2] = true;
    reading.temperature = 6.5f;
    reading.humidity = 70;
    reading.pressure = 1013;
    CompositeScreen combined;
    combined.begin(copy, 0);
    combined.setReading(reading, "0565");
    combined.setTransport(300, true, false, false);
    assert(copy.scrollLevel == 3 && combined.level() == 3);
    std::tm time{};
    time.tm_hour = 12; time.tm_min = 34; time.tm_sec = 56;
    Frame first, moved, unchanged;
    combined.update(0, &time);
    combined.render(first);
    const size_t line = (7 * Frame::width + 2) * 3;
    assert(first.rgb[line] == 0x12 && first.rgb[line + 1] == 0x34 && first.rgb[line + 2] == 0x56);
    auto hasColor = [&](int left, int right, uint32_t color) {
        for (int y = 0; y < 7; ++y) for (int x = left; x < right; ++x) {
            const size_t p = (y * Frame::width + x) * 3;
            if (first.rgb[p] == (color >> 16) && first.rgb[p+1] == ((color >> 8) & 255) &&
                first.rgb[p+2] == (color & 255)) return true;
        }
        return false;
    };
    assert(hasColor(0, 20, 0x00ff00));
    assert(hasColor(20, 48, 0x0000ff));
    assert(hasColor(48, 64, 0x00ffff));
    auto cyan = [&](int x, int y) {
        const size_t p = (y * Frame::width + x) * 3;
        return first.rgb[p] == 0 && first.rgb[p+1] == 255 && first.rgb[p+2] == 255;
    };
    assert(cyan(61, 1) && cyan(63, 5));
    assert(cyan(63, 2) && cyan(62, 3) && cyan(61, 4));
    int percentPixels = 0;
    for (int y = 1; y <= 5; ++y) for (int x = 60; x <= 64; ++x) percentPixels += cyan(x, y);
    assert(percentPixels == 5);
    assert(hasColor(64, 96, 0xffffff));
    bool pressureAtEdge = false;
    for (int y = 1; y <= 5; ++y) {
        const size_t p = (y * Frame::width + Frame::width - 1) * 3;
        pressureAtEdge |= first.rgb[p] == 255 && first.rgb[p+1] == 255 && first.rgb[p+2] == 255;
    }
    assert(pressureAtEdge);
    combined.update(500, &time);
    combined.render(moved);
    assert(!(first == moved));
    combined.update(501, &time);
    combined.render(unchanged);
    assert(moved == unchanged);
    ScreenConfig slow = copy;
    slow.scrollLevel = 1;
    CompositeScreen slowScreen;
    slowScreen.begin(slow, 0);
    slowScreen.setReading(reading, "0565");
    slowScreen.setTransport(300, true, false, false);
    slowScreen.update(0, &time);
    slowScreen.setTransport(900, true, false, true);
    assert(slowScreen.busy());
    slowScreen.setTransport(300, true, false, false);
    assert(!slowScreen.busy());
    Frame slowStart;
    slowScreen.render(slowStart);
    slowScreen.update(1000, &time);
    slowScreen.render(unchanged);
    assert(slowScreen.level() == 1 && !(moved == unchanged));
    // Even after a long transfer, each step moves exactly one pixel.
    for (int y = 9; y < Frame::height; ++y) for (int x = 0; x < Frame::width - 1; ++x) {
        const size_t dst = (y * Frame::width + x) * 3;
        const size_t src = dst + 3;
        for (int c = 0; c < 3; ++c) assert(unchanged.rgb[dst+c] == slowStart.rgb[src+c]);
    }
    for (unsigned level : {4u, 5u}) {
        ScreenConfig fast = copy;
        fast.scrollLevel = level;
        strcpy(fast.text, "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
        CompositeScreen screen;
        screen.begin(fast, 0);
        screen.setTransport(300, true, false, false);
        screen.update(0, &time);
        Frame before, after;
        screen.render(before);
        screen.update(1000, &time);
        screen.render(after);
        const int step = level == 4 ? 8 : 12;
        for (int y = 9; y < Frame::height; ++y) for (int x = 0; x < 80; ++x) {
            const size_t dst = (y * Frame::width + x) * 3;
            for (int c = 0; c < 3; ++c) assert(after.rgb[dst+c] == before.rgb[dst + step*3+c]);
        }
    }
    doc["scrollLevel"] = 6;
    assert(!ConfigManager::screenFrom(doc.as<JsonObjectConst>(), slow));
    doc["scrollLevel"] = 0;
    assert(ConfigManager::screenFrom(doc.as<JsonObjectConst>(), slow));
    slowScreen.begin(slow, 0);
    assert(slowScreen.effectiveSpeed() == 0);
    combined.update(5000, &time);
    combined.render(unchanged);
    for (size_t p = 0; p < Frame::bytes / 2; ++p) assert(first.rgb[p] == unchanged.rgb[p]);
    Config cfg;
    cfg.screenCount = 2;
    cfg.screens[0].clock = false;
    cfg.screens[0].font = ScreenFont::Classic;
    cfg.screens[0].scroll = true;
    cfg.screens[0].nativeScroll = true;
    strcpy(cfg.screens[0].text, "Běží");
    cfg.screens[1] = copy;
    cfg.screens[1].id = 2;
    ScreenManager screens;
    screens.activate(cfg, 1, 0);
    screens.tick(cfg, 0, nullptr);
    assert(screens.nativeText());
    screens.activate(cfg, 2, 1000, Transition::Fade);
    assert(!screens.animating());
    puts("Kombinovaná obrazovka, adaptivní posun a přepnutí z nativního textu: OK");
}

int main() {
    packetTest();
    graphicsTest();
    clockTest();
    timeScreensTest();
    playlistTest();
    playlistRestoreTest();
    singlePassTest();
    dailyAndTransitionTest();
    dailyWindowTest();
    scrollTest();
    combinedTest();
    combinedDisplayTest();
    displayScheduleTest();
    effectsTest();
    backupTest();
    lowercaseTest();
    nativeTextTest();
    validationTest();
    weatherTest();
    compositeScreenTest();
    weatherFallbackTest();
    notificationTest();
}
