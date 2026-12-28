#include "WeatherClient.h"
#include "WeatherFallback.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>

namespace {
// HTTPClient decodes chunked responses into this bounded buffer.
class BodyBuffer : public Stream {
public:
    char data[512]{};
    size_t used = 0;
    size_t write(uint8_t byte) override { return write(&byte, 1); }
    size_t write(const uint8_t* src, size_t count) override {
        if (count > sizeof(data) - 1 - used) return 0;
        memcpy(data + used, src, count);
        used += count;
        data[used] = 0;
        return count;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
};
}

uint32_t WeatherClient::requiredHeap() {
    return WeatherPolicy::WorkerStack + WeatherPolicy::NetworkReserve;
}

void WeatherClient::poll(const char* station, bool online, uint32_t now) {
    if (!station || !*station) return;
    bool start = false;
    portENTER_CRITICAL(&mux);
    if (strcmp(state.station, station)) {
        strlcpy(state.station, station, sizeof(state.station));
        state.reading = {};
        state.httpCode = state.networkError = 0;
        state.source = "none";
        ++revision;
        attempted = success = failed = false;
        retryMs = WeatherPolicy::InitialRetry;
    }
    const uint32_t interval = failed ? retryMs : 600000;
    if (online && !state.busy && (!attempted || now - lastAttempt >= interval)) {
        state.busy = true;
        attempted = true;
        lastAttempt = now;
        strlcpy(runningStation, state.station, sizeof(runningStation));
        start = true;
    }
    portEXIT_CRITICAL(&mux);
    if (!start) return;
    const uint32_t heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const uint32_t block = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    portENTER_CRITICAL(&mux);
    state.heapBefore = heap;
    state.largestBlock = block;
    portEXIT_CRITICAL(&mux);
    if (WeatherPolicy::enoughMemory(heap, block) &&
        xTaskCreate(run, "wxmet", WeatherPolicy::WorkerStack, this, 1, nullptr) == pdPASS) return;
    portENTER_CRITICAL(&mux);
    state.busy = false;
    state.httpCode = -2;
    state.networkError = 0;
    failed = true;
    lastAttempt = now;
    retryMs = WeatherPolicy::nextRetry(retryMs);
    portEXIT_CRITICAL(&mux);
}

void WeatherClient::run(void* self) {
    auto* weather = static_cast<WeatherClient*>(self);
    weather->fetch();
    const uint32_t freeStack = uxTaskGetStackHighWaterMark(nullptr);
    portENTER_CRITICAL(&weather->mux);
    weather->state.stackFree = freeStack;
    portEXIT_CRITICAL(&weather->mux);
    vTaskDelete(nullptr);
}

void WeatherClient::fetch() {
    char station[33], url[96];
    uint32_t started;
    portENTER_CRITICAL(&mux);
    strlcpy(station, runningStation, sizeof(station));
    started = revision;
    portEXIT_CRITICAL(&mux);
    snprintf(url, sizeof(url), "http://wxmet.cz/api/v1/station/%s", station);
    int code = -1, networkError = 0;
    WeatherReading reading;
    bool ok = false;
    {
        WiFiClient client;
        HTTPClient http;
        http.setConnectTimeout(8000);
        http.setTimeout(8000);
        http.useHTTP10(true);
        http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
        if (http.begin(client, url)) {
            const int response = http.GET();
            code = response < 0 ? -1 : response;
            if (response < 0) networkError = response;
            if (response == 200) {
                BodyBuffer body;
                const int size = http.getSize();
                if (size >= int(sizeof(body.data))) code = -4;
                else {
                    const int count = http.writeToStream(&body);
                    JsonDocument doc;
                    ok = count > 0 && (size < 0 || count == size) &&
                         !deserializeJson(doc, body.data, DeserializationOption::NestingLimit(4)) &&
                         WeatherData::parse(doc.as<JsonObjectConst>(), reading);
                    if (!ok) code = -4;
                }
            }
            http.end();
        }
    }
    const uint32_t now = millis();
    portENTER_CRITICAL(&mux);
    if (!strcmp(station, state.station) && started == revision) {
        state.httpCode = code;
        state.networkError = networkError;
        failed = !ok;
        if (ok) {
            state.reading = reading;
            lastSuccess = now;
            success = true;
            state.source = "esp32";
            retryMs = WeatherPolicy::InitialRetry;
        } else {
            lastAttempt = now;
            retryMs = WeatherPolicy::nextRetry(retryMs);
        }
    }
    state.busy = false;
    portEXIT_CRITICAL(&mux);
}

WeatherClient::Status WeatherClient::status(uint32_t now) {
    portENTER_CRITICAL(&mux);
    Status copy = state;
    copy.ageMs = success ? now - lastSuccess : 0;
    copy.fresh = success && copy.ageMs < WeatherFallback::Timeout;
    if (!copy.fresh) copy.reading = {};
    portEXIT_CRITICAL(&mux);
    return copy;
}
