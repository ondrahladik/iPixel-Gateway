#include "TextScreen.h"
#include "FontManager.h"
#include "ConfigManager.h"
#include "TextStyle.h"
#include <algorithm>

bool TextScreen::isScrolling() const { return scrolling && config && config->speed > 0 && !(config->singlePass && passesCompleted); }
uint32_t TextScreen::intervalMs() const {
    return isScrolling() && !(config->nativeScroll && config->background == 0 && !config->pauseMs) ? 25 : 200;
}

void TextScreen::begin(const ScreenConfig& settings, uint32_t now) {
    config = &settings;
    last = now;
    phase = 0;
    passesCompleted = 0;
    bold = settings.font == ScreenFont::Bold;
    scale = settings.scale ? settings.scale : (FontManager::measure(settings.text, 2, bold) <= Frame::width ? 2 : 1);
    const int width = FontManager::measure(settings.text, scale, bold);
    textWidth = width;
    period = std::max(width + 16, Frame::width);
    scrolling = width && (!settings.singlePass || settings.speed > 0) && (settings.singlePass || settings.scroll || (settings.autoScroll && width > Frame::width));
    x = settings.align == 0 ? 0 : settings.align == 1 ? (Frame::width - width) / 2 : Frame::width - width;
    if (scrolling) x = settings.singlePass && (!settings.nativeScroll || settings.pauseMs) ?
        (settings.reverseScroll ? -width : Frame::width) : 0;
}

void TextScreen::update(uint32_t now, const std::tm*) {
    if (!scrolling || !config->speed) return;
    // Single-pass frames are advanced by ScreenManager after a BLE acknowledgement.
    if (config->singlePass) return;
    // Position follows elapsed time. BLE may skip intermediate frames without slowing the text.
    const uint64_t pause = uint64_t(config->pauseMs) * config->speed;
    const uint64_t cycle = uint64_t(period) * 1000 + pause;
    const uint64_t total = phase + uint64_t(now - last) * config->speed;
    const uint64_t completed = total / cycle;
    passesCompleted = completed >= UINT32_MAX - passesCompleted ? UINT32_MAX : passesCompleted + completed;
    phase = total % cycle;
    last = now;
    const int position = phase > pause ? (phase - pause) / 1000 : 0;
    x = config->reverseScroll ? position : -position;
}

uint8_t TextScreen::scrollSpeed() const { return config ? config->speed : 0; }

void TextScreen::restartSinglePass() {
    if (!config || !config->singlePass) return;
    passesCompleted = 0;
    x = config->reverseScroll ? -textWidth : Frame::width;
}

void TextScreen::stepSinglePass() {
    if (!scrolling || !config || !config->singlePass || passesCompleted) return;
    x += config->reverseScroll ? 1 : -1;
    if (config->reverseScroll ? x >= Frame::width : x <= -textWidth) passesCompleted = 1;
}

void TextScreen::render(Frame& frame) const {
    if (config->singlePass && passesCompleted) {
        frame.clear(0);
        return;
    }
    frame.clear(config->background);
    const int y = (Frame::height - (2 + 7 * scale)) / 2;
    TextStyle::draw(frame, *config, x, y, scale, bold);
    if (scrolling && !config->singlePass) TextStyle::draw(frame, *config, x + (config->reverseScroll ? -period : period), y, scale, bold);
}
