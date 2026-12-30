#include "IPixelDisplay.h"
#include "NativeText.h"
#include "ConfigManager.h"
#include <algorithm>
#include <ctime>

using namespace IPixelProtocol;

void IPixelDisplay::bind(NimBLEClient* link, NimBLERemoteCharacteristic* writer, QueueHandle_t notifications) {
    client = link;
    tx = writer;
    notices = notifications;
}

void IPixelDisplay::report(const char* type, const uint8_t* bytes, size_t count, size_t limit) {
    if (!trace) return;
    char hex[68]{};
    for (size_t i = 0; i < std::min(count, limit); ++i) snprintf(hex + i * 3, 4, "%02x ", bytes[i]);
    log.add("BLE %s %u B %s", type, static_cast<unsigned>(count), hex);
}

bool IPixelDisplay::write(const uint8_t* bytes, size_t count) {
    const auto limit = attPayload(client->getMTU());
    const uint32_t started = millis();
    const uint32_t budget = std::clamp<size_t>(((count + limit - 1) / limit) * 40, 2400, 10000);
    const bool response = tx->canWrite();
    while (count) {
        const size_t part = std::min(limit, count);
        if (!client->isConnected() || millis() - started > budget || !tx->writeValue(bytes, part, response))
            return false;
        bytes += part;
        count -= part;
        if (!response && count) vTaskDelay(pdMS_TO_TICKS(12) + 1);
    }
    return true;
}

IPixelDisplay::Result IPixelDisplay::send(const uint8_t* bytes, size_t count, uint8_t expected, Notice* reply) {
    xQueueReset(notices);
    report("TX", bytes, count, 15);
    if (!write(bytes, count)) return Result::Transport;
    return waitReply(read16(bytes + 2), expected, reply);
}

IPixelDisplay::Result IPixelDisplay::waitReply(uint16_t opcode, uint8_t expected, Notice* reply) {
    const uint32_t started = millis();
    while (client->isConnected() && millis() - started < 900) {
        Notice received{};
        if (xQueueReceive(notices, &received, pdMS_TO_TICKS(30) + 1) != pdTRUE) continue;
        report("RX", received.data, received.size, 20);
        if (reply) {
            if (!matches(received.data, received.size, opcode)) continue;
            const size_t minLength = opcode == IPixelProtocol::identify ? 11 : 8;
            if (received.size < minLength) continue;
            *reply = received;
            return Result::Ok;
        }
        if (received.size != 5 || read16(received.data) != 5) continue;
        const auto echoed = read16(received.data + 2);
        if (echoed != opcode && echoed != 0) continue;
        if (received.data[4] == expected) return Result::Ok;
        if (received.data[4] == 0) return Result::Rejected;
    }
    return client->isConnected() ? Result::Timeout : Result::Transport;
}

IPixelDisplay::Result IPixelDisplay::identify(Notice& reply) {
    time_t now = time(nullptr);
    std::tm local{};
    if (now > 1700000000) localtime_r(&now, &local);
    const uint8_t cmd[] = {8,0,1,128,uint8_t(local.tm_hour),uint8_t(local.tm_min),uint8_t(local.tm_sec),0};
    return send(cmd, sizeof(cmd), 0, &reply);
}

IPixelDisplay::Result IPixelDisplay::version(Notice& reply) {
    const uint8_t cmd[] = {4,0,5,128};
    return send(cmd, sizeof(cmd), 0, &reply);
}

IPixelDisplay::Result IPixelDisplay::set(uint16_t code, uint8_t value) {
    const uint8_t cmd[] = {5,0,uint8_t(code),uint8_t(code >> 8),value};
    auto result = send(cmd, sizeof(cmd), 1, nullptr);
    if (result == Result::Rejected) result = send(cmd, sizeof(cmd), 1, nullptr);
    return result;
}

IPixelDisplay::Result IPixelDisplay::power(bool on) { return set(IPixelProtocol::power, on); }
IPixelDisplay::Result IPixelDisplay::brightness(uint8_t value) { return set(IPixelProtocol::brightness, value); }

IPixelDisplay::Result IPixelDisplay::show(const Frame& frame) {
    encodeImage(frame, packet);
    return send(packet.data(), packet.size(), 3, nullptr);
}

IPixelDisplay::Result IPixelDisplay::showText(const ScreenConfig& settings, Frame& scratch) {
    if (!client || !tx || !notices) return Result::Transport;
    const size_t size = NativeText::capacity(settings);
    const size_t limit = attPayload(client->getMTU());
    struct StreamBuffer {
        IPixelDisplay* display;
        size_t limit, used = 0, sent = 0;
        uint32_t started = 0, budget = 0;
        bool response = false, attempted = false;
        uint8_t bytes[512];
    } buffer{this, limit};
    buffer.response = tx->canWrite();
    buffer.budget = std::clamp<size_t>(((size + limit - 1) / limit) * 40, 2400, 10000);
    const auto flush = [](StreamBuffer& b) {
        if (!b.used) return true;
        if (!b.sent) b.started = millis();
        else if (!b.response) vTaskDelay(pdMS_TO_TICKS(12) + 1);
        b.attempted = true;
        if (millis() - b.started > b.budget || !b.display->write(b.bytes, b.used)) return false;
        b.sent += b.used;
        b.used = 0;
        return true;
    };
    struct SinkContext {
        StreamBuffer* buffer;
        decltype(flush)* flushFn;
    } context{&buffer, &flush};
    const auto collect = [](void* opaque, const uint8_t* bytes, size_t count) {
        auto& ctx = *static_cast<SinkContext*>(opaque);
        auto& b = *ctx.buffer;
        while (count) {
            const size_t part = std::min(count, b.limit - b.used);
            memcpy(b.bytes + b.used, bytes, part);
            b.used += part;
            bytes += part;
            count -= part;
            if (b.used == b.limit && !(*ctx.flushFn)(b)) return false;
        }
        return true;
    };
    xQueueReset(notices);
    if (!NativeText::stream(settings, scratch, collect, &context) || !flush(buffer))
        return buffer.attempted ? Result::Transport : Result::Rejected;
    if (buffer.sent != size) return Result::Transport;
    if (trace) log.add("BLE nativni text %u B", static_cast<unsigned>(size));
    return waitReply(0x0100, 3, nullptr);
}

bool IPixelDisplay::repair(const Frame& frame) {
    for (uint8_t x = 0; x < 2; ++x) {
        const size_t i = x * 3;
        const uint8_t cmd[] = {10,0,5,1,0,frame.rgb[i],frame.rgb[i+1],frame.rgb[i+2],x,0};
        report("TX", cmd, sizeof(cmd), sizeof(cmd));
        if (!write(cmd, sizeof(cmd))) return false;
    }
    return true;
}
