#pragma once
#include "ConfigManager.h"
#include "IPixelDisplay.h"
#include <atomic>

class BLEManager : private NimBLEScanCallbacks {
public:
    struct Device { char name[49]; char address[18]; uint8_t type; int16_t rssi; };
    static constexpr size_t MaxDevices = 16;
    struct Status {
        const char* state = "starting";
        bool connected = false, ready = false, scanning = false, inFlight = false, confirmed = false, native = false, nativeRejected = false;
        uint8_t model = 0, passwordFlag = 0, waiting = 0;
        uint16_t mtu = 0;
        int16_t rssi = 0;
        uint32_t ok = 0, failed = 0, reconnects = 0, ms = 0, desiredId = 0, confirmedId = 0;
        char firmware[40]{}, address[18]{}, name[49]{};
    };
    explicit BLEManager(Logger& logger) : log(logger), panel(logger) {}
    bool begin();
    void configure(const Config& cfg);
    void reinitialize();
    bool scan();
    size_t devices(Device (&list)[MaxDevices]);
    Status status();
    void publish(const Frame& frame, bool scrolling = false);
    void setNative(const ScreenConfig* settings);
    void setAutoOff(bool off);
    bool snapshot(bool confirmed, Frame& dest, uint32_t& id);
private:
    struct Control {
        char address[18]{}, name[49]{};
        uint8_t addressType = 0, brightness = 35;
        bool enabled = true, power = true, debug = false, repairPixels = false;
        uint32_t generation = 0;
    };
    void onResult(const NimBLEAdvertisedDevice* device) override;
    static void run(void* self);
    void loop();
    void updateStatus();
    void close(const char* reason);
    bool connect(const Control& settings);
    bool takeover(const Control& settings);
    bool transfer(const Frame& frame, uint32_t id, bool repairPixels);
    bool apply(const Control& settings);
    void scheduleRetry();
    void state(const char* value);
    Logger& log;
    IPixelDisplay panel;
    SemaphoreHandle_t mutex = nullptr;
    QueueHandle_t notices = nullptr;
    NimBLEClient* client = nullptr;
    NimBLEScan* scanner = nullptr;
    Control desired, applied;
    Status shared, worker;
    Device found[MaxDevices]{};
    size_t count = 0;
    Frame wanted, confirmed, sending;
    ScreenConfig nativeSettings;
    uint32_t nativeRevision = 0, nativeSent = 0, nativeRejected = 0, nativePublishedRevision = 0, nativeRejectedPublishedRevision = 0;
    bool autoOff = false;
    bool nativeWanted = false;
    uint32_t generation = 0, confirmedId = 0;
    bool scanRequest = false, haveConfirmed = false, scrollFrame = false;
    uint32_t nextTry = 0, retryMs = 1000, lastRssi = 0, lastFrame = 0, readySince = 0;
    bool seenReady = false, blocked = false;
};
