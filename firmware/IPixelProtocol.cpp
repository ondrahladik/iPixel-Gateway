#include "IPixelProtocol.h"
#include <algorithm>

namespace IPixelProtocol {

uint32_t crc32(const uint8_t* bytes, size_t count) {
    uint32_t crc = 0xffffffffu;
    while (count--) {
        crc ^= *bytes++;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

uint16_t read16(const uint8_t* bytes) {
    return bytes[0] | (uint16_t(bytes[1]) << 8);
}

static void writeLE(uint8_t* dest, uint32_t value, size_t size) {
    for (size_t i = 0; i < size; ++i) dest[i] = value >> (i * 8);
}

void encodeImage(const Frame& frame, ImagePacket& packet) {
    writeLE(packet.data(), packet.size(), 2);
    writeLE(packet.data() + 2, image, 2);
    packet[4] = 0;
    writeLE(packet.data() + 5, frame.rgb.size(), 4);
    writeLE(packet.data() + 9, crc32(frame.rgb.data(), frame.rgb.size()), 4);
    packet[13] = 0;
    packet[14] = transientSlot;
    std::copy(frame.rgb.begin(), frame.rgb.end(), packet.begin() + headerBytes);
}

bool matches(const uint8_t* bytes, size_t count, uint16_t opcode) {
    return count >= 4 && read16(bytes) == count && read16(bytes + 2) == opcode;
}

size_t attPayload(uint16_t mtu) {
    return mtu < 23 ? 20 : std::min<size_t>(mtu - 3, 512);
}
}
