#include "SystemManager.h"
#include <esp_timer.h>

uint64_t SystemManager::uptime() { return esp_timer_get_time() / 1000000; }

void SystemManager::schedule(uint32_t now, uint32_t wait) {
    deadline = now + wait;
    pending = true;
}

void SystemManager::tick(uint32_t now) const {
    if (pending && int32_t(now - deadline) >= 0) ESP.restart();
}
