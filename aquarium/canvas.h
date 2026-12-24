#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include "config.h"

// ============================================================
// 内存帧缓冲画布：所有绘制先写进 RAM，最后一次性整屏推送到 ST7789
// ============================================================
class FrameCanvas : public Adafruit_GFX {
public:
  uint16_t* buf = nullptr;

  FrameCanvas(int16_t w, int16_t h) : Adafruit_GFX(w, h) {}

  bool alloc() {
    size_t bytes = (size_t)WIDTH * HEIGHT * sizeof(uint16_t); // 240*240*2
    buf = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!buf) buf = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
    if (!buf) buf = (uint16_t*)malloc(bytes);
    return buf != nullptr;
  }

  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (!buf) return;
    if ((uint16_t)x >= (uint16_t)WIDTH || (uint16_t)y >= (uint16_t)HEIGHT) return;
    buf[(int32_t)y * WIDTH + x] = BSWAP16(color);
  }

  void fillScreen(uint16_t color) override {
    if (!buf) return;
    uint32_t n = (uint32_t)WIDTH * HEIGHT;
    uint16_t c = BSWAP16(color);
    for (uint32_t i = 0; i < n; i++) buf[i] = c;
  }

  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
    if (!buf || w <= 0 || h <= 0) return;
    int16_t x0 = (x > 0) ? x : 0;
    int16_t y0 = (y > 0) ? y : 0;
    int16_t x1 = (x + w < WIDTH)  ? (int16_t)(x + w)  : WIDTH;
    int16_t y1 = (y + h < HEIGHT) ? (int16_t)(y + h) : HEIGHT;
    if (x0 >= x1 || y0 >= y1) return;
    for (int16_t yy = y0; yy < y1; yy++) {
      uint16_t* p = buf + (int32_t)yy * WIDTH + x0;
      uint16_t cb = BSWAP16(color);
      for (int16_t xx = x0; xx < x1; xx++) *p++ = cb;
    }
  }

  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
    fillRect(x, y, w, 1, color);
  }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override {
    fillRect(x, y, 1, h, color);
  }
};
