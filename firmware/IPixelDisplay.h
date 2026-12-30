#pragma once
#include "IPixelProtocol.h"
#include <NimBLEDevice.h>
#include "Logger.h"
struct ScreenConfig;

class IPixelDisplay {
public:
    enum class Result { Ok, Rejected, Timeout, Transport };
    struct Notice { uint8_t size; uint8_t data[20]; };

    explicit IPixelDisplay(Logger& logger) : log(logger) {}
    void bind(NimBLEClient* link, NimBLERemoteCharacteristic* writer, QueueHandle_t notifications);
    void debug(bool enabled) { trace = enabled; }
    Result identify(Notice& reply);
    Result version(Notice& reply);
    Result power(bool on);
    Result brightness(uint8_t value);
    Result show(const Frame& frame);
    Result showText(const ScreenConfig& settings, Frame& scratch);
    bool repair(const Frame& frame);
private:
    Result set(uint16_t code, uint8_t value);
    Result send(const uint8_t* bytes, size_t count, uint8_t expected, Notice* reply);
    Result waitReply(uint16_t opcode, uint8_t expected, Notice* reply);
    bool write(const uint8_t* bytes, size_t count);
    void report(const char* type, const uint8_t* bytes, size_t count, size_t limit);
    Logger& log;
    NimBLEClient* client = nullptr;
    NimBLERemoteCharacteristic* tx = nullptr;
    QueueHandle_t notices = nullptr;
    IPixelProtocol::ImagePacket packet{};
    bool trace = false;
};
