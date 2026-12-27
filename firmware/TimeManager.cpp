#include "TimeManager.h"
#include <esp_sntp.h>

std::atomic<uint32_t> TimeManager::last{0};

void TimeManager::begin() {
    sntp_set_time_sync_notification_cb([](struct timeval* value) { last.store(value->tv_sec); });
}

void TimeManager::configure(const char* tz, const char* server) {
    configTzTime(tz, server);
}

bool TimeManager::local(std::tm& result) const {
    const time_t now = time(nullptr);
    return last.load() != 0 && localtime_r(&now, &result);
}
