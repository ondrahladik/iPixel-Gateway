#pragma once
#include <cstdint>

namespace WeatherPolicy {
constexpr uint32_t WorkerStack = 4096, NetworkReserve = 4096;
constexpr uint32_t InitialRetry = 30000, MaxRetry = 600000;
constexpr bool enoughMemory(uint32_t heap, uint32_t block) {
    return heap >= WorkerStack + NetworkReserve && block >= WorkerStack;
}
constexpr uint32_t nextRetry(uint32_t current) {
    return current >= MaxRetry / 2 ? MaxRetry : current * 2;
}
}
