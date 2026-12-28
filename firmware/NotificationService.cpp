#include "NotificationService.h"

bool NotificationService::submit(JsonObjectConst object, const NotificationSettings& defaults) {
    NotificationMessage message;
    if (!queue || !NotificationData::messageFrom(object, defaults, message)) return false;
    return xQueueOverwrite(queue, &message) == pdTRUE;
}
