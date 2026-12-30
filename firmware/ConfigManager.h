#pragma once
#include <ArduinoJson.h>
#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#else
class String;
#endif

constexpr size_t MaxScreens = 12, MaxEntries = 16, MaxStoredConfigBytes = 8192;
enum class ScreenFont : uint8_t { Segment, Bitmap, Classic, Bold };
enum class TextEffect : uint8_t { None, Gradient, Rainbow };

struct ScreenConfig {
    uint32_t id = 0;
    char name[49] = "Hodiny";
    char text[241] = "";
    static constexpr uint32_t InheritColor = 0x1000000;
    uint32_t color = 0xff9f43, background = 0, colonColor = InheritColor;
    ScreenFont font = ScreenFont::Bitmap;
    uint8_t scale = 0, align = 1, speed = 16, scrollLevel = 1;
    bool clock = true, timer = false, stopwatch = false, weather = false, composite = false, blink = false, scroll = false, autoScroll = true, nativeScroll = false, lowercase = false;
    bool timerFixed = false;
    uint16_t timerMinute = 720;
    uint8_t timerSecond = 0;
    uint32_t timerSeconds = 7200;
    char timerDate[11] = "";
    bool timeDisplay() const { return clock || timer || stopwatch; }
    TextEffect textEffect = TextEffect::None;
    uint32_t effectColor = 0x00aaff;
    uint16_t pauseMs = 0;
    bool reverseScroll = false, singlePass = false, nativeGap = false;
    char station[33] = "";
    uint32_t valueColors[3] = {0xffffff, 0xffffff, 0xffffff};
    uint32_t labelColors[3] = {0x66ccff, 0x66ccff, 0x66ccff};
    uint32_t lineColor = 0x4488aa;
    bool showLines = true;
    uint32_t clockColor = 0xff9f43;
};

struct PlaylistEntry {
    uint32_t id = 0;
    uint16_t seconds = 10;
};

enum class PlaylistMode : uint8_t { Interval, Daily, Combined };
enum class Transition : uint8_t { None, Fade, Slide, Wipe };

struct ScheduleEntry {
    uint32_t id = 0;
    uint16_t minute = 0;
    uint32_t seconds = 10;
};

struct NotificationSettings {
    bool webhookEnabled = true;
    uint16_t duration = 10, passes = 1;
    bool endOnPasses = false, singlePass = false;
    uint32_t color = 0xffffff, background = 0;
    ScreenFont font = ScreenFont::Classic;
    uint8_t speed = 16, align = 1;
    bool scroll = false, autoScroll = true, lowercase = true, nativeScroll = false, reverseScroll = false;
    uint8_t scale = 0;
    TextEffect textEffect = TextEffect::None;
    uint32_t effectColor = 0x00aaff;
    uint16_t pauseMs = 0;
};

struct Config {
    char hostname[33] = "ipixel-gateway";
    char ntp[97] = "pool.ntp.org";
    char tz[97] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
    char address[18] = "", displayName[49] = "";
    uint8_t addressType = 0, brightness = 35, screenCount = 1, entryCount = 0;
    bool enabled = true, power = true, repeat = true, debug = false, repairPixels = false;
    bool displaySchedule = false;
    uint16_t displayOffFrom = 1320, displayOffTo = 420;
    uint32_t active = 1, nextId = 2;
    NotificationSettings notifications;
    ScreenConfig screens[MaxScreens]{};
    PlaylistEntry entries[MaxEntries]{};
    ScheduleEntry schedule[MaxEntries]{};
    uint8_t scheduleCount = 0;
    bool scheduleAutostart = false;
    PlaylistMode playlistMode = PlaylistMode::Interval;
    Transition transition = Transition::None;
    uint16_t transitionMs = 600;
    Config() { screens[0].id = 1; }
    int index(uint32_t id) const;
};

class ConfigManager {
public:
    bool begin();
    bool commit(const Config& next);
    bool wipe();
#ifdef ARDUINO
    const Config& get() const { return current; }
    const char* token() const { return secret; }
    bool hasPlaylistState() const { return playlistStatePresent; }
    bool savedPlaylistRunning() const { return playlistRunning; }
    bool playlistStateMatches(bool running) const { return playlistStatePresent ? playlistRunning == running : !running; }
    bool savePlaylistRunning(bool running);
#endif
    bool authorized(const String& value) const;

    static bool screenFrom(JsonObjectConst object, ScreenConfig& screen);
    static void screenTo(JsonObject object, const ScreenConfig& screen);
    static bool playlistFrom(JsonObjectConst object, Config& config);
    static void playlistTo(JsonObject object, const Config& config);
    static bool settingsFrom(JsonObjectConst object, Config& config);
    static void settingsTo(JsonObject object, const Config& config);
    static bool macValid(const char* value);
    static void backupTo(JsonObject object, const Config& config, bool includeSecrets = false);
    static bool backupFrom(JsonObjectConst object, Config& config);
private:
#ifdef ARDUINO
    Preferences nvs;
    Config current;
    char secret[33]{};
    String lastSaved;
    bool storage = false, playlistStatePresent = false, playlistRunning = false;
#endif
};
