#include "BLEManager.h"
#include <algorithm>

namespace {
class Lock {
public:
    explicit Lock(SemaphoreHandle_t mutex) : handle(mutex) { xSemaphoreTake(handle, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(handle); }
private:
    SemaphoreHandle_t handle;
};
using Result = IPixelDisplay::Result;
const char* description(Result result) {
    switch (result) {
        case Result::Rejected: return "rejected";
        case Result::Timeout: return "ack_timeout";
        case Result::Transport: return "gatt_error";
        default: return "ok";
    }
}
}

bool BLEManager::begin() {
    mutex = xSemaphoreCreateMutex();
    notices = xQueueCreate(12, sizeof(IPixelDisplay::Notice));
    if (!mutex || !notices) return false;
    return xTaskCreate(run, "ipixel-ble", 8192, this, 1, nullptr) == pdPASS;
}

void BLEManager::configure(const Config& cfg) {
    if (!mutex) return;
    Lock lock(mutex);
    if (strcasecmp(desired.address, cfg.address) || desired.addressType != cfg.addressType ||
        desired.enabled != cfg.enabled) ++desired.generation;
    strlcpy(desired.address, cfg.address, sizeof(desired.address));
    strlcpy(desired.name, cfg.displayName, sizeof(desired.name));
    desired.addressType = cfg.addressType;
    desired.brightness = cfg.brightness;
    desired.enabled = cfg.enabled;
    desired.power = cfg.power;
    desired.debug = cfg.debug;
    desired.repairPixels = cfg.repairPixels;
}

void BLEManager::reinitialize() {
    if (!mutex) return;
    Lock lock(mutex);
    ++desired.generation;
}

bool BLEManager::scan() {
    if (!mutex) return false;
    Lock lock(mutex);
    if (scanRequest || shared.scanning) return false;
    scanRequest = true;
    return true;
}

size_t BLEManager::devices(Device (&list)[MaxDevices]) {
    if (!mutex) return 0;
    Lock lock(mutex);
    std::copy_n(found, count, list);
    return count;
}

BLEManager::Status BLEManager::status() {
    if (!mutex) return {};
    Lock lock(mutex);
    Status out = shared;
    out.native = out.native && nativeWanted && nativePublishedRevision == nativeRevision;
    out.nativeRejected = nativeWanted && nativeRejectedPublishedRevision == nativeRevision;
    out.scanning = out.scanning || scanRequest;
    out.desiredId = generation;
    out.confirmedId = confirmedId;
    out.confirmed = haveConfirmed;
    out.waiting = generation != confirmedId || !haveConfirmed;
    return out;
}

void BLEManager::publish(const Frame& frame, bool scrolling) {
    if (!mutex) return;
    Lock lock(mutex);
    scrollFrame = scrolling;
    if (generation && wanted == frame) return;
    wanted = frame;
    if (++generation == 0) ++generation;
}

void BLEManager::setAutoOff(bool off) {
    if (!mutex) return;
    Lock lock(mutex);
    autoOff = off;
}

void BLEManager::setNative(const ScreenConfig* settings) {
    if (!mutex) return;
    Lock lock(mutex);
    const bool enabled = settings != nullptr;
    const bool changed = enabled && (strcmp(nativeSettings.text, settings->text) ||
        nativeSettings.color != settings->color || nativeSettings.background != settings->background ||
        nativeSettings.font != settings->font || nativeSettings.scale != settings->scale ||
        nativeSettings.speed != settings->speed || nativeSettings.lowercase != settings->lowercase ||
        nativeSettings.textEffect != settings->textEffect || nativeSettings.effectColor != settings->effectColor ||
        nativeSettings.reverseScroll != settings->reverseScroll || nativeSettings.singlePass != settings->singlePass ||
        nativeSettings.nativeGap != settings->nativeGap);
    if (nativeWanted == enabled && !changed) return;
    nativeWanted = enabled;
    if (enabled) nativeSettings = *settings;
    if (++nativeRevision == 0) ++nativeRevision;
}

bool BLEManager::snapshot(bool ack, Frame& dest, uint32_t& id) {
    if (!mutex) return false;
    Lock lock(mutex);
    if (ack && !haveConfirmed) return false;
    dest = ack ? confirmed : wanted;
    id = ack ? confirmedId : generation;
    return true;
}

void BLEManager::onResult(const NimBLEAdvertisedDevice* device) {
    if (!device->isConnectable()) return;
    const auto name = device->getName();
    if (name.rfind("LED_BLE", 0) != 0 && !device->isAdvertisingService(NimBLEUUID(IPixelProtocol::service))) return;
    const auto address = device->getAddress();
    const auto str = address.toString();
    Lock lock(mutex);
    size_t index = 0;
    while (index < count && (strcasecmp(found[index].address, str.c_str()) || found[index].type != address.getType())) ++index;
    if (index == MaxDevices) return;
    if (index == count) ++count;
    auto& candidate = found[index];
    strlcpy(candidate.name, name.c_str(), sizeof(candidate.name));
    for (char& ch : candidate.name) if (ch && static_cast<unsigned char>(ch) < 32) ch = ' ';
    strlcpy(candidate.address, str.c_str(), sizeof(candidate.address));
    candidate.type = address.getType();
    candidate.rssi = device->getRSSI();
}

void BLEManager::run(void* context) {
    static_cast<BLEManager*>(context)->loop();
}

void BLEManager::updateStatus() {
    worker.connected = client && client->isConnected();
    worker.scanning = scanner->isScanning();
    Lock lock(mutex);
    shared = worker;
    nativePublishedRevision = nativeSent;
    nativeRejectedPublishedRevision = nativeRejected;
}

void BLEManager::state(const char* value) {
    worker.state = value;
    updateStatus();
}

void BLEManager::close(const char* reason) {
    if (client && client->isConnected()) client->disconnect();
    worker.ready = false;
    worker.inFlight = false;
    worker.native = false;
    nativeSent = 0;
    worker.mtu = 0;
    worker.rssi = 0;
    worker.model = 0;
    worker.passwordFlag = 0;
    worker.firmware[0] = 0;
    {
        Lock lock(mutex);
        haveConfirmed = false;
        confirmedId = 0;
    }
    if (reason) state(reason);
}

void BLEManager::scheduleRetry() {
    nextTry = millis() + retryMs;
    retryMs = std::min<uint32_t>(retryMs * 2, 60000);
}

bool BLEManager::connect(const Control& settings) {
    strlcpy(worker.address, settings.address, sizeof(worker.address));
    strlcpy(worker.name, settings.name, sizeof(worker.name));
    state("connecting");
    if (!client) {
        client = NimBLEDevice::createClient();
        if (!client) { state("no_client"); return false; }
        client->setConnectTimeout(4000);
        client->setConnectionParams(12, 24, 0, 400);
    }
    if (!client->connect(NimBLEAddress(std::string(settings.address), settings.addressType))) {
        state("connect_failed");
        return false;
    }
    state("initializing");
    const auto service = client->getService(NimBLEUUID(IPixelProtocol::service));
    if (!service) { close("missing_service"); return false; }
    auto tx = service->getCharacteristic(NimBLEUUID(IPixelProtocol::writer));
    auto rx = service->getCharacteristic(NimBLEUUID(IPixelProtocol::notifier));
    if (!tx || !rx || (!tx->canWrite() && !tx->canWriteNoResponse()) || !rx->canNotify()) {
        close("missing_characteristic");
        return false;
    }
    xQueueReset(notices);
    if (!rx->subscribe(true, [queue = notices](NimBLERemoteCharacteristic*, uint8_t* data, size_t size, bool) {
        if (size > sizeof(IPixelDisplay::Notice::data) || size < 4) return;
        IPixelDisplay::Notice notice{};
        notice.size = size;
        memcpy(notice.data, data, size);
        xQueueSend(queue, &notice, 0);
    })) {
        close("subscribe_failed");
        return false;
    }
    worker.mtu = client->getMTU();
    worker.rssi = client->getRssi();
    panel.bind(client, tx, notices);
    return true;
}

bool BLEManager::transfer(const Frame& frame, uint32_t id, bool repairPixels) {
    const uint32_t started = millis();
    worker.inFlight = true;
    updateStatus();
    Result result = panel.show(frame);
    if (result == Result::Rejected) {
        ++worker.failed;
        result = panel.show(frame);
    }
    worker.inFlight = false;
    worker.ms = millis() - started;
    lastFrame = millis();
    if (result != Result::Ok) {
        ++worker.failed;
        state(description(result));
        return false;
    }
    ++worker.ok;
    {
        Lock lock(mutex);
        confirmed = frame;
        confirmedId = id;
        haveConfirmed = true;
    }
    if (repairPixels && !panel.repair(frame)) log.add("BLE oprava prvních pixelů selhala");
    updateStatus();
    return true;
}

bool BLEManager::takeover(const Control& settings) {
    IPixelDisplay::Notice info{};
    auto result = panel.identify(info);
    if (result != Result::Ok) {
        state(description(result));
        return false;
    }
    worker.model = info.data[4];
    worker.passwordFlag = info.data[10];
    log.add("BLE model 0x%02x, MTU %u, příznak hesla 0x%02x", worker.model, worker.mtu, worker.passwordFlag);
    if (worker.model != IPixelProtocol::model96x16) {
        blocked = true;
        state("unsupported_model");
        return false;
    }
    IPixelDisplay::Notice version{};
    if (panel.version(version) == Result::Ok) {
        snprintf(worker.firmware, sizeof(worker.firmware), "%u.%02u / %u.%02u",
                 version.data[4], version.data[5], version.data[6], version.data[7]);
    }
    if (settings.power) {
        result = panel.power(true);
        if (result == Result::Ok) {
            sending.clear(0);
            if (!transfer(sending, 0, settings.repairPixels)) return false;
        }
        if (result == Result::Ok) result = panel.brightness(settings.brightness);
        if (result == Result::Ok) {
            uint32_t id;
            snapshot(false, sending, id);
            if (!transfer(sending, id, settings.repairPixels)) return false;
        }
    } else result = panel.power(false);
    if (result != Result::Ok) {
        state(description(result));
        return false;
    }
    worker.ready = true;
    readySince = millis();
    applied = settings;
    if (seenReady) ++worker.reconnects;
    seenReady = true;
    state("ready");
    log.add("BLE displej připraven");
    return true;
}

bool BLEManager::apply(const Control& settings) {
    Result result = Result::Ok;
    if (applied.power != settings.power) result = panel.power(settings.power);
    if (result == Result::Ok && settings.power &&
        (applied.brightness != settings.brightness || !applied.power)) result = panel.brightness(settings.brightness);
    if (result != Result::Ok) {
        state(description(result));
        return false;
    }
    const bool force = !applied.power || applied.repairPixels != settings.repairPixels;
    if (!applied.power && settings.power) {
        nativeSent = 0;
        worker.native = false;
    }
    applied = settings;
    bool useNative;
    uint32_t revision;
    ScreenConfig textSettings;
    {
        Lock lock(mutex);
        useNative = nativeWanted;
        revision = nativeRevision;
        if (useNative) textSettings = nativeSettings;
    }
    if (settings.power && useNative && nativeRejected != revision) {
        if (nativeSent == revision && worker.native) return true;
        worker.inFlight = true;
        updateStatus();
        const auto started = millis();
        result = panel.showText(textSettings, sending);
        worker.ms = millis() - started;
        worker.inFlight = false;
        if (result == Result::Ok) {
            nativeSent = revision;
            worker.native = true;
            ++worker.ok;
            {
                Lock lock(mutex);
                haveConfirmed = false;
                confirmedId = 0;
            }
            updateStatus();
            return true;
        }
        ++worker.failed;
        nativeRejected = revision;
        updateStatus();
        if (result != Result::Rejected) {
            log.add("Nativní text bez potvrzení, po obnově spojení použiji RGB");
            state(description(result));
            return false;
        }
        log.add("Nativní text odmítnut, návrat k RGB");
    }
    if (worker.native) {
        worker.native = false;
        nativeSent = 0;
        Lock lock(mutex);
        haveConfirmed = false;
    }
    uint32_t id = 0;
    {
        Lock lock(mutex);
        if (force) haveConfirmed = false;
        // Send only the newest frame. A scrolling frame bypasses the static refresh limit.
        const bool due = scrollFrame || millis() - lastFrame >= 120;
        if (settings.power && due && (!haveConfirmed || confirmedId != generation)) {
            id = generation;
            sending = wanted;
        }
    }
    return !id || transfer(sending, id, settings.repairPixels);
}

void BLEManager::loop() {
    NimBLEDevice::init("");
    NimBLEDevice::setMTU(503);
    scanner = NimBLEDevice::getScan();
    scanner->setScanCallbacks(this, true);
    scanner->setActiveScan(true);
    scanner->setInterval(160);
    scanner->setWindow(48);
    scanner->setMaxResults(0);
    uint32_t selection = 0;
    state("idle");
    for (;;) {
        Control config;
        bool request;
        {
            Lock lock(mutex);
            config = desired;
            config.power = config.power && !autoOff;
            request = scanRequest;
            if (request) count = 0;
        }
        panel.debug(config.debug);
        if (request) {
            scanner->start(4500, false, true);
            updateStatus();
            Lock lock(mutex);
            scanRequest = false;
        }
        if (selection != config.generation) {
            selection = config.generation;
            close("idle");
            nativeRejected = 0;
            blocked = false;
            retryMs = 1000;
            nextTry = millis();
        }
        const uint32_t now = millis();
        if (!config.enabled || !*config.address) {
            if (worker.connected || worker.ready) close("idle");
        } else if (client && client->isConnected() && worker.ready) {
            if (!apply(config)) {
                log.add("BLE selhání transakce: %s", worker.state);
                close(nullptr);
                scheduleRetry();
            } else {
                if (now - readySince >= 15000) retryMs = 1000;
                if (now - lastRssi >= 10000) {
                    lastRssi = now;
                    worker.rssi = client->getRssi();
                }
            }
        } else {
            if (worker.ready) {
                close("lost_link");
                scheduleRetry();
                log.add("BLE spojení ztraceno");
            } else if (!blocked && !scanner->isScanning() && int32_t(now - nextTry) >= 0) {
                if (!connect(config) || !takeover(config)) {
                    const char* reason = worker.state;
                    const uint8_t model = worker.model;
                    const uint8_t passwordFlag = worker.passwordFlag;
                    log.add("BLE inicializace: %s", reason);
                    close(nullptr);
                    worker.model = model;
                    worker.passwordFlag = passwordFlag;
                    scheduleRetry();
                }
            }
        }
        updateStatus();
        vTaskDelay(pdMS_TO_TICKS(15) + 1);
    }
}
