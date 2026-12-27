#pragma once
#include "GraphicsEngine.h"

namespace IPixelProtocol {
constexpr uint16_t service = 0x00fa, writer = 0xfa02, notifier = 0xfa03;
constexpr uint16_t identify = 0x8001, version = 0x8005, brightness = 0x8004;
constexpr uint16_t image = 0x0002, diy = 0x0104, power = 0x0107, pixel = 0x0105;
constexpr uint8_t transientSlot = 0, model96x16 = 0x84;
constexpr size_t headerBytes = 15;
using ImagePacket = std::array<uint8_t, headerBytes + Frame::bytes>;
uint32_t crc32(const uint8_t* bytes, size_t count);
uint16_t read16(const uint8_t* bytes);
void encodeImage(const Frame& frame, ImagePacket& packet);
bool matches(const uint8_t* bytes, size_t count, uint16_t opcode);
size_t attPayload(uint16_t mtu);
}
