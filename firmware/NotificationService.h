#pragma once
#include "NotificationData.h"
#include <Arduino.h>

class NotificationService {
public:
    bool begin() { queue = xQueueCreate(1, sizeof(NotificationMessage)); return queue != nullptr; }
    bool submit(JsonObjectConst object, const NotificationSettings& defaults);
    bool take(NotificationMessage& message) { return queue && xQueueReceive(queue, &message, 0) == pdTRUE; }
private:
    QueueHandle_t queue = nullptr;
};
