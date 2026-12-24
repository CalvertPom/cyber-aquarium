#pragma once
#include <math.h>
#include <string.h>
#include <Adafruit_GFX.h>
#include "canvas.h"
#include "config.h"
#include "photo.h"

extern FrameCanvas g;

// ============================================================
// 基础数学 / 颜色混合
// ============================================================
inline float clampf(float v, float a = 0.0f, float b = 1.0f) {
  return v < a ? a : (v > b ? b : v);
}
inline float smoothf(float e0, float e1, float x) {
  float t = clampf((x - e0) / (e1 - e0));
  return t * t * (3.0f - 2.0f * t);
}
inline float gaussf(float x) { return expf(-x * x); }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

inline uint16_t C565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

// 带透明度的写像素（RGB565 域内混合），直接写进当前帧缓冲 g.buf
inline void putPx(int x, int y, float r, float gr, float b, float a) {
  if (a <= 0.004f) return;
  if ((unsigned)x >= TFT_W || (unsigned)y >= TFT_H) return;
  if (a > 1.0f) a = 1.0f;
  uint16_t c = C565((uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r)),
                    (uint8_t)(gr < 0 ? 0 : (gr > 255 ? 255 : gr)),
                    (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b)));
  uint16_t& dRaw = g.buf[(int32_t)y * TFT_W + x];
  uint16_t d = BSWAP16(dRaw);
  float dr = (d >> 11) & 0x1F, dg = (d >> 5) & 0x3F, db = d & 0x1F;
  float cr = (c >> 11) & 0x1F, cg = (c >> 5) & 0x3F, cb = c & 0x1F;
  int rr = (int)(dr + (cr - dr) * a + 0.5f);
  int gg = (int)(dg + (cg - dg) * a + 0.5f);
  int bb = (int)(db + (cb - db) * a + 0.5f);
  if (rr > 31) rr = 31;
  if (gg > 63) gg = 63;
  if (bb > 31) bb = 31;
  dRaw = BSWAP16((uint16_t)((rr << 11) | (gg << 5) | bb));
}

inline void putPx8(int x, int y, uint8_t r, uint8_t g8, uint8_t b, float a) {
  putPx(x, y, r, g8, b, a);
}

inline void fillPx(int x, int y, float r, float g8, float b) { putPx(x, y, r, g8, b, 1.0f); }

// 直接以 RGB565 + 8bit alpha 混合写像素（精灵 blit 用，避免浮点解包）
inline void putPx565(int x, int y, uint16_t c, uint8_t a) {
  if (a == 0 || (unsigned)x >= TFT_W || (unsigned)y >= TFT_H) return;
  uint16_t& dRaw = g.buf[(int32_t)y * TFT_W + x];
  uint16_t d = BSWAP16(dRaw);
  int dr = (d >> 11) & 0x1F, dg = (d >> 5) & 0x3F, db = d & 0x1F;
  int cr = (c >> 11) & 0x1F, cg = (c >> 5) & 0x3F, cb = c & 0x1F;
  dr += ((cr - dr) * (int)a) >> 8;
  dg += ((cg - dg) * (int)a) >> 8;
  db += ((cb - db) * (int)a) >> 8;
  dRaw = BSWAP16((uint16_t)((dr << 11) | (dg << 5) | db));
}

static uint16_t* bgBuf = nullptr;

// ============================================================
// 增量刷新：帧间只恢复上一帧动态元素覆盖过的小区域（从内部 RAM 背景拷回），
// 整幅 115KB 背景 memcpy 改为几 KB~十几 KB，省下 ~15ms/帧。
// ============================================================
#define MAX_DIRTY 96
static int dirtyPrev[MAX_DIRTY][4];
static int dirtyPrevN = 0;
static int dirtyCur[MAX_DIRTY][4];
static int dirtyCurN = 0;

inline void restoreRect(int x0, int y0, int x1, int y1) {
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > TFT_W - 1) x1 = TFT_W - 1;
  if (y1 > TFT_H - 1) y1 = TFT_H - 1;
  if (x0 > x1 || y0 > y1) return;
  size_t n = (size_t)(x1 - x0 + 1) * sizeof(uint16_t);
  for (int y = y0; y <= y1; y++)
    memcpy(g.buf + (int32_t)y * TFT_W + x0, bgBuf + (int32_t)y * TFT_W + x0, n);
}

inline void markDirty(int x0, int y0, int x1, int y1) {
  if (dirtyCurN < MAX_DIRTY) {
    dirtyCur[dirtyCurN][0] = x0; dirtyCur[dirtyCurN][1] = y0;
    dirtyCur[dirtyCurN][2] = x1; dirtyCur[dirtyCurN][3] = y1;
    dirtyCurN++;
  }
}

inline void beginFrameDirty() {
  for (int i = 0; i < dirtyPrevN; i++)
    restoreRect(dirtyPrev[i][0], dirtyPrev[i][1], dirtyPrev[i][2], dirtyPrev[i][3]);
  dirtyPrevN = 0;
  dirtyCurN = 0;
}

inline void endFrameDirty() {
  dirtyPrevN = dirtyCurN;
  memcpy(dirtyPrev, dirtyCur, sizeof(int) * 4 * dirtyCurN);
}

inline float hash2(float x, float y) {
  float v = sinf(x * 127.1f + y * 311.7f) * 43758.5453f;
  return v - floorf(v);
}

// 图元：像素级 RGBA 合成
struct Pig {
  float r = 0, g = 0, b = 0, a = 0;
  inline void over(float cr, float cg, float cb, float ca) {
    if (ca <= 0.003f) return;
    if (ca > 1.0f) ca = 1.0f;
    float k = a * (1.0f - ca);
    float na = ca + k;
    if (na <= 0.0001f) return;
    r = (cr * ca + r * k) / na;
    g = (cg * ca + g * k) / na;
    b = (cb * ca + b * k) / na;
    a = na;
  }
};

// 椭圆软边覆盖度
inline float ellA(float u, float v, float cu, float cv, float ru, float rv, float fe) {
  float dx = (u - cu) / ru, dy = (v - cv) / rv;
  float d2 = dx * dx + dy * dy;
  if (d2 > 1.6f) return 0.0f;
  float d = sqrtf(d2);
  float rmin = ru < rv ? ru : rv;
  return clampf((1.0f - d) * rmin / fe);
}

// ============================================================
// 背景：照片级水族箱静帧（photo.h 240x240，字节交换后的 RGB565），
// 先做棱镜暗场调校写入 bgBuf；动态元素在其上叠加
// ============================================================

// 底床沙面线（黄金虾虎贴底用；按照片中底床位置标定）
inline float sandLine(float x) {
  return 207.0f + 2.0f * sinf(x * 0.040f + 0.5f);
}

// 暗场调校（分光棱镜成像关键）：整屏压暗 + 四周渐黑，让鱼体成为暗场中唯一亮体
// baseK = 画面中心亮度系数，fallK = 向四周衰减的幅度（淡水 / 深海 / 珊瑚礁 三套主题各自标定）
inline void darkenForPrism(float baseK, float fallK) {
  for (int y = 0; y < TFT_H; y++) {
    float dy = (y - 116.0f) / 126.0f;
    float dy2 = dy * dy;
    for (int x = 0; x < TFT_W; x++) {
      float dx = (x - 120.0f) / 126.0f;
      float d2 = dx * dx + dy2;
      float k = baseK - fallK * smoothf(0.15f, 1.10f, d2);
      uint16_t c = BSWAP16(bgBuf[(int32_t)y * TFT_W + x]);
      int r = (int)(((c >> 11) & 31) * k);
      int gg = (int)(((c >> 5) & 63) * k);
      int b = (int)((c & 31) * k);
      bgBuf[(int32_t)y * TFT_W + x] = BSWAP16((uint16_t)((r << 11) | (gg << 5) | b));
    }
  }
}

inline void buildBackground(const uint16_t* src, float baseK, float fallK) {
  memcpy(bgBuf, src, (size_t)TFT_W * TFT_H * sizeof(uint16_t));
  darkenForPrism(baseK, fallK);
}


// ============================================================
// 动态场景元素
// ============================================================
// 水面波光：16 帧相位动画预渲染（PSRAM，每帧含 0..17 行的 bg+水光合成），运行时只 memcpy
#define SURF_H 18
#define SURF_N 16
#define SURF_PERIOD 3.696f     // 与 t*1.7 rad/s（周期 2π/1.7）对齐
static uint16_t* surfFrames = nullptr;

inline void buildSurfacePhases() {
  if (!surfFrames)
    surfFrames = (uint16_t*)heap_caps_malloc((size_t)SURF_N * TFT_W * SURF_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (!surfFrames) return;
  uint16_t* saved = g.buf;
  for (int k = 0; k < SURF_N; k++) {
    uint16_t* fr = surfFrames + (size_t)k * TFT_W * SURF_H;
    memcpy(fr, bgBuf, (size_t)TFT_W * SURF_H * sizeof(uint16_t));
    g.buf = fr;
    float t = (float)k / SURF_N * SURF_PERIOD;
    for (int y = 0; y < SURF_H; y++) {
      float fy = 1.0f - y / 18.0f;
      float a0 = 0.15f * powf(fy, 1.4f);
      float wa = sinf(y * 1.3f + t * 2.0f) * 0.015f;
      float yr = t * 1.7f + sinf(y * 0.9f + t) * 1.6f;
      float yb = -t * 2.6f + y * 2.1f;
      for (int x = 0; x < TFT_W; x++) {
        float shimmer = 0.5f + 0.5f * sinf(x * 0.10f + yr);
        float s2 = sinf(x * 0.23f + yb);
        float streak = 0.0f;
        if (s2 > 0.0f) { float q = s2 * s2; streak = q * q; }
        putPx(x, y, 214, 240, 250, a0 + wa + 0.055f * shimmer * fy * fy + 0.075f * streak * fy * fy * fy);
      }
    }
  }
  g.buf = saved;
}

static int surfCurK = 0;

inline void drawSurface(uint32_t ms) {
  if (!surfFrames) return;
  int k = (int)((ms % 3696) * (SURF_N / SURF_PERIOD)) % SURF_N;
  surfCurK = k;
  memcpy(g.buf, surfFrames + (size_t)k * TFT_W * SURF_H, (size_t)TFT_W * SURF_H * sizeof(uint16_t));
}

// ============================================================
// 场景主题：淡水（蝴蝶鲤/斗鱼/虾虎）、深海（夜光水母）、珊瑚礁（小丑鱼与珊瑚礁）
// 切换鱼种时重建背景、暗场系数与水面相位帧（一次性 ~100ms）
// ============================================================
enum ThemeId { TH_FRESH = 0, TH_DEEP = 1, TH_REEF = 2 };
static int curTheme = -1;
static bool causticHas = false;      // 焦散缓存是否有效（切主题时作废，避免残留旧底图）
static uint32_t causticLast = 0;

inline int themeForSpecies(int sp) {
  if (sp == SP_JELLY) return TH_DEEP;
  if (sp == SP_REEF || sp == SP_NUDI) return TH_REEF;
  return TH_FRESH;
}

inline void setTheme(int th) {
  if (th == curTheme) return;
  curTheme = th;
  const uint16_t* src = PHOTO_BG;
  float baseK = 0.72f, fallK = 0.46f;
  if (th == TH_DEEP)      { src = DEEP_BG; baseK = 0.48f; fallK = 0.30f; }   // 深海：更暗，让荧光成为唯一亮源
  else if (th == TH_REEF) { src = REEF_BG; baseK = 0.74f; fallK = 0.44f; }
  buildBackground(src, baseK, fallK);
  buildSurfacePhases();
  memcpy(g.buf, bgBuf, (size_t)TFT_W * TFT_H * sizeof(uint16_t));
  dirtyPrevN = 0;
  dirtyCurN = 0;
  causticHas = false;
}

// 从当前水面相位帧恢复一小块（用于 HUD 区域清理，保留水光）
inline void restoreSurfaceRect(int x0, int y0, int x1, int y1) {
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > TFT_W - 1) x1 = TFT_W - 1;
  if (y1 > SURF_H - 1) y1 = SURF_H - 1;
  if (x0 > x1 || y0 > y1) return;
  const uint16_t* fr = surfFrames + (size_t)surfCurK * TFT_W * SURF_H;
  size_t n = (size_t)(x1 - x0 + 1) * sizeof(uint16_t);
  for (int y = y0; y <= y1; y++)
    memcpy(g.buf + (int32_t)y * TFT_W + x0, fr + (int32_t)y * TFT_W + x0, n);
}

// 沙面流动的焦散光斑（约 5Hz 刷新，缓存条带 196..226 行；内层无三角函数）
#define CAUS_Y0 196
#define CAUS_H  30
inline void drawCaustics(uint32_t ms) {
  static uint16_t cache[TFT_W * CAUS_H];
  if (!causticHas || ms - causticLast >= 200) {
    causticHas = true; causticLast = ms;
    // 重要：先把条带整段铺回未经焦散叠加的干净背景，再画本次光斑。
    // 否则 putPx 会把新光斑叠加在上一轮缓存的光斑上，亮度每 200ms 累加一次，
    // 十几秒后会在 196..225 行从三处光斑（x≈60/122/184）挤出横贯全屏的亮带。
    memcpy(g.buf + CAUS_Y0 * TFT_W, bgBuf + CAUS_Y0 * TFT_W, CAUS_H * TFT_W * sizeof(uint16_t));
    float t = ms / 1000.0f;
    for (int k = 0; k < 3; k++) {
      // 光斑在沙面上方小幅横向漂移；中心与漂移幅度收紧到屏幕中部，
      // 避免最左/最右光斑长期贴着左下角/右下角形成「固定色带」。
      float cx = 74 + k * 46 + sinf(t * (0.72f + 0.13f * k) + k * 2.1f) * 18;
      float cy = 199 + k * 6 + sinf(t * 0.9f + k * 1.7f) * 2.6f;
      float rx = 20 + k * 3, ry = 5.2f;
      float aK = 0.028f + 0.013f * sinf(t * 1.6f + k * 1.7f);
      for (int y = (int)(cy - ry - 2); y <= (int)(cy + ry + 2); y++) {
        for (int x = (int)(cx - rx - 2); x <= (int)(cx + rx + 2); x++) {
          float dx = (x - cx) / rx, dy = (y - cy) / ry;
          float d2 = dx * dx + dy * dy;
          if (d2 < 1.0f) putPx(x, y, 186, 232, 240, (1.0f - d2) * aK);
        }
      }
    }
    memcpy(cache, g.buf + CAUS_Y0 * TFT_W, CAUS_H * TFT_W * sizeof(uint16_t));
  } else {
    memcpy(g.buf + CAUS_Y0 * TFT_W, cache, CAUS_H * TFT_W * sizeof(uint16_t));
  }
}

inline void drawDust(uint32_t ms) {
  static int pxp[26], pyp[26];
  static bool has = false;
  if (has) {
    for (int i = 0; i < 26; i++) restoreRect(pxp[i], pyp[i], pxp[i], pyp[i]);
  }
  has = true;
  float t = ms / 1000.0f;
  for (int i = 0; i < 26; i++) {
    int x = (int)(fmodf(i * 53 + 17 + sinf(t * 0.22f + i) * 14, 236.0f)) + 2;
    float yy = fmodf(i * 37 + 29 + t * (3.0f + (i % 3)), 190.0f) + 6;
    float a = 0.20f + 0.16f * sinf(t * 0.9f + i * 1.7f);
    pxp[i] = x; pyp[i] = (int)yy;
    putPx(x, (int)yy, 196, 232, 244, a > 0 ? a : 0);
  }
}

inline void drawBubbles(uint32_t ms, bool on) {
  if (!on) return;
  float t = ms / 1000.0f;
  for (int i = 0; i < 9; i++) {
    float per = 3.4f + (i % 3) * 0.5f;
    float p = fmodf(t + i * 0.83f, per) / per;
    float y = 202 - p * 192;
    // 起点在右下小范围内分散，避免 9 个气泡叠成一条「固定在右下角」的亮柱
    float x = 190 + (i % 4) * 9 + sinf(p * 11.0f + i * 2.1f) * (2.0f + 3.0f * p) - p * 6;
    float r = 1.2f + (i % 4) * 0.7f;
    markDirty((int)(x - r - 3), (int)(y - r - 3), (int)(x + r + 3), (int)(y + r + 3));
    int x0 = (int)x, y0 = (int)y;
    int ri = (int)r + 1;
    for (int yy = y0 - ri; yy <= y0 + ri + 1; yy++) {
      for (int xx = x0 - ri; xx <= x0 + ri + 1; xx++) {
        float ddx = xx - x, ddy = yy - y;
        float d = sqrtf(ddx * ddx + ddy * ddy);
        if (d < r - 0.2f) putPx(xx, yy, 170, 220, 240, 0.10f);
        else if (d < r + 0.9f) {
          float a = (1.0f - fabsf(d - r) / 0.9f) * 0.55f;
          putPx(xx, yy, 210, 240, 250, a);
        }
        float hx = xx - (x - r * 0.35f), hy = yy - (y - r * 0.35f);
        if (sqrtf(hx * hx + hy * hy) < 0.8f) putPx(xx, yy, 255, 255, 255, 0.85f);
      }
    }
  }
}

// 椭圆柔光光晕（加色感的半透明叠加；用于水母生物荧光与浮游生物）
inline void drawGlow(float cx, float cy, float rx, float ry, float cr, float cg, float cb, float a) {
  if (a <= 0.004f) return;
  int x0 = (int)(cx - rx) - 1, x1 = (int)(cx + rx) + 1;
  int y0 = (int)(cy - ry) - 1, y1 = (int)(cy + ry) + 1;
  markDirty(x0, y0, x1, y1);
  for (int y = y0; y <= y1; y++) {
    float dy = (y - cy) / ry;
    for (int x = x0; x <= x1; x++) {
      float dx = (x - cx) / rx;
      float d2 = dx * dx + dy * dy;
      if (d2 < 1.0f) {
        float w = 1.0f - d2;
        putPx(x, y, cr, cg, cb, a * w * w);
      }
    }
  }
}

inline void drawRipple(float x, float y, float rad, float a) {
  markDirty((int)(x - rad - 2), (int)(y - rad * 0.30f - 3), (int)(x + rad + 2), (int)(y + rad * 0.30f + 4));
  for (int k = 0; k < 56; k++) {
    float ang = k * 6.28318f / 56.0f;
    int px = (int)(x + cosf(ang) * rad);
    int py = (int)(y + sinf(ang) * rad * 0.30f);
    putPx(px, py, 206, 238, 248, a * 0.75f);
    putPx(px, py + 1, 170, 220, 240, a * 0.35f);
  }
}

struct RippleFx { bool on; float x, y; uint32_t born; float r0; uint32_t dur; };
extern RippleFx ripples[MAX_RIPPLES];

inline void drawRipples(uint32_t ms) {
  for (int i = 0; i < MAX_RIPPLES; i++) {
    RippleFx& r = ripples[i];
    if (!r.on) continue;
    uint32_t el = ms - r.born;
    if (el > r.dur) { r.on = false; continue; }
    float p = el / (float)r.dur;
    drawRipple(r.x, r.y, r.r0 + p * 13.0f, 0.38f * (1.0f - p));
  }
}

inline void drawPelletFx(float x, float y, float r, int kind, float t, int seed) {
  // kind 0: 蝴蝶鲤浮水粮(棕橙) 1: 斗鱼颗粒(暗红) 2: 虾虎沉底虾粮(红棕)
  // kind 3: 水母浮游生物(青白荧光) 4: 小丑鱼薄片(橙黄)
  if (kind == SP_JELLY) {
    // 浮游生物：一团发光的青白色小光点，带柔光晕
    float tw = 0.72f + 0.28f * sinf(t * 3.1f + seed * 1.7f);
    drawGlow(x, y, r * 3.4f, r * 3.4f, 110, 226, 250, 0.26f * tw);
    markDirty((int)(x - r - 2), (int)(y - r - 2), (int)(x + r + 2), (int)(y + r + 2));
    for (int yy = (int)(y - r - 1); yy <= (int)(y + r + 1); yy++)
      for (int xx = (int)(x - r - 1); xx <= (int)(x + r + 1); xx++) {
        float ddx = xx - x, ddy = yy - y;
        float d = sqrtf(ddx * ddx + ddy * ddy);
        if (d < r + 0.8f) {
          float a = clampf((r + 0.8f - d) / 1.2f) * tw;
          putPx(xx, yy, 150 + 80 * a, 228 + 20 * a, 248, a * 0.95f);
        }
      }
    return;
  }
  if (kind == SP_NUDI) {
    // 绿藻片：沉到礁石/沙面的绿色薄片，叶羊海蛞蝓爬过去刮食
    markDirty((int)(x - r - 3), (int)(y - r - 3), (int)(x + r + 4), (int)(y + r + 4));
    for (int yy = (int)(y - r - 1); yy <= (int)(y + r + 2); yy++)
      for (int xx = (int)(x - r - 2); xx <= (int)(x + r + 2); xx++) {
        float ddx = (xx - x) / (r + 0.6f), ddy = (yy - y) / (r * 0.62f + 0.4f);
        float d2 = ddx * ddx + ddy * ddy;
        if (d2 < 1.0f) putPx(xx, yy, 120, 196, 108, (1.0f - d2) * 0.85f + 0.12f);
      }
    return;
  }
  float baseR = 176, baseG = 96, baseB = 46;
  float hiR = 232, hiG = 176, hiB = 110;
  if (kind == 1) { baseR = 150; baseG = 54; baseB = 40; hiR = 214; hiG = 122; hiB = 92; }
  if (kind == 2) { baseR = 166; baseG = 84; baseB = 48; hiR = 224; hiG = 152; hiB = 106; }
  if (kind == SP_REEF)  { baseR = 198; baseG = 112; baseB = 50; hiR = 250; hiG = 202; hiB = 132; }
  x += sinf(t * 1.3f + seed) * 1.2f;
  markDirty((int)(x - r - 3), (int)(y - r - 4), (int)(x + r + 4), (int)(y + r + 5));
  for (int yy = (int)(y - r - 3); yy <= (int)(y + r + 4); yy++) {
    for (int xx = (int)(x - r - 2); xx <= (int)(x + r + 3); xx++) {
      float ddx = xx - x, ddy = yy - y;
      float d = sqrtf(ddx * ddx + ddy * ddy);
      if (d < r + 1.0f) {
        float a = clampf((r + 1.0f - d) / 1.2f);
        float lit = clampf(0.5f - ddy / (r * 1.6f) + ddx / (r * 4.0f));
        putPx(xx, yy, mixf(baseR * 0.55f, baseR, lit), mixf(baseG * 0.55f, baseG, lit), mixf(baseB * 0.55f, baseB, lit), a);
      }
      float hx = xx - (x - r * 0.32f), hy = yy - (y - r * 0.34f);
      float hr = r * 0.28f < 0.8f ? 0.8f : r * 0.28f;
      if (sqrtf(hx * hx + hy * hy) < hr) putPx(xx, yy, hiR, hiG, hiB, 0.8f);
    }
  }
}

extern uint32_t fxToastUntil;
extern int fxToastKind;

inline void drawHud(int species, float hunger) {
  if (surfFrames) restoreSurfaceRect(4, 3, 116, 17);
  else restoreRect(4, 3, 116, 17);
  // 左上角小胶囊：物种色点 + 饱食条
  for (int yy = 4; yy < 17; yy++) {
    for (int xx = 4; xx < 74; xx++) {
      if ((xx < 6 || xx > 71) && (yy < 6 || yy > 14)) continue;
      putPx(xx, yy, 8, 26, 40, 0.42f);
    }
  }
  float dr = 255, dg = 246, db = 236;
  if (species == SP_BETTA) { dr = 90; dg = 150; db = 250; }
  if (species == SP_GOBY)  { dr = 255; dg = 210; db = 60; }
  if (species == SP_JELLY) { dr = 120; dg = 235; db = 255; }
  if (species == SP_REEF)  { dr = 255; dg = 132; db = 108; }
  if (species == SP_NUDI)  { dr = 150; dg = 226; db = 120; }
  for (int yy = 8; yy < 13; yy++)
    for (int xx = 8; xx < 13; xx++) {
      float ddx = xx - 10.2f, ddy = yy - 10.2f;
      if (sqrtf(ddx * ddx + ddy * ddy) < 2.0f) putPx(xx, yy, dr, dg, db, 0.95f);
    }
  for (int yy = 9; yy < 12; yy++)
    for (int xx = 16; xx < 66; xx++) putPx(xx, yy, 40, 68, 88, 0.75f);
  int w = (int)(50.0f * clampf(hunger / 100.0f));
  for (int yy = 9; yy < 12; yy++)
    for (int xx = 16; xx < 16 + w; xx++) putPx(xx, yy, dr, dg, db, 0.92f);

  // 互动提示标记：投喂 / 逗它一下后 1.5 秒在右上角闪烁，让互动立刻可见
  uint32_t now = millis();
  if (now < fxToastUntil) {
    float a = 0.55f + 0.45f * sinf(now * 0.018f);
    float mr = 255, mg = 224, mb = 120;                 // 投喂：暖黄
    if (fxToastKind == 2) { mr = 140; mg = 238; mb = 255; }  // 逗弄：青蓝
    for (int yy = 4; yy < 17; yy++)
      for (int xx = 80; xx < 114; xx++) {
        float ddx = (xx - 97.0f) / 17.0f, ddy = (yy - 10.5f) / 6.5f;
        if (ddx * ddx + ddy * ddy < 1.0f) putPx(xx, yy, 8, 26, 40, 0.62f * a);
      }
    for (int yy = 6; yy < 12; yy++)
      for (int xx = 96; xx < 99; xx++) putPx(xx, yy, mr, mg, mb, 0.95f * a);
    for (int yy = 13; yy < 15; yy++)
      for (int xx = 96; xx < 99; xx++) putPx(xx, yy, mr, mg, mb, 0.95f * a);
  }
}

// 粒子（沙尘 / 气泡）
struct Particle { float x, y, vx, vy, grav; int life; uint8_t r, g8, b; uint8_t r0; bool bubble; };
extern Particle particles[MAX_PARTICLES];

inline void spawnParticle(float x, float y, float vx, float vy, float grav, int life, uint8_t cr, uint8_t cg, uint8_t cb, bool bubble, uint8_t r0) {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].life <= 0) {
      Particle& p = particles[i];
      p.x = x; p.y = y; p.vx = vx; p.vy = vy; p.grav = grav; p.life = life;
      p.r = cr; p.g8 = cg; p.b = cb; p.bubble = bubble; p.r0 = r0;
      return;
    }
  }
}

inline void drawParticles() {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    Particle& p = particles[i];
    if (p.life <= 0) continue;
    p.x += p.vx; p.y += p.vy; p.vy += p.grav; p.life--;
    int x = (int)p.x, y = (int)p.y;
    if (!p.bubble) markDirty((int)(x - p.r0 - 2), (int)(y - p.r0 - 2), (int)(x + p.r0 + 2), (int)(y + p.r0 + 2));
    if (p.bubble) {
      drawRipple(x, y, p.r0, 0.5f);
      putPx(x, y, 255, 255, 255, 0.6f);
    } else {
      float r = p.r0 <= 1 ? 1.0f : (float)p.r0;
      for (int yy = (int)(y - r); yy <= (int)(y + r); yy++)
        for (int xx = (int)(x - r); xx <= (int)(x + r); xx++) {
          float dx = xx - x, dy = yy - y;
          if (dx * dx + dy * dy <= r * r) putPx(xx, yy, p.r, p.g8, p.b, 0.85f);
        }
    }
  }
}

// ============================================================
// 鱼类绘制：屏幕像素 → 鱼体局部坐标 (u 头为正, v 向下为正)，逐像素着色
// ============================================================
struct FishBox { float ca, sa; int x0, x1, y0, y1; };

inline void fishBox(float cx, float cy, int dir, float scale, float pitch,
                    float u0, float u1, float v0, float v1, FishBox& b) {
  b.ca = cosf(pitch); b.sa = sinf(pitch);
  float xs[4], ys[4];
  const float us[4] = {u0, u0, u1, u1};
  const float vs[4] = {v0, v1, v0, v1};
  for (int i = 0; i < 4; i++) {
    xs[i] = cx + dir * (us[i] * b.ca + vs[i] * b.sa) * scale;
    ys[i] = cy + (-us[i] * b.sa + vs[i] * b.ca) * scale;
  }
  float minx = xs[0], maxx = xs[0], miny = ys[0], maxy = ys[0];
  for (int i = 1; i < 4; i++) {
    if (xs[i] < minx) minx = xs[i];
    if (xs[i] > maxx) maxx = xs[i];
    if (ys[i] < miny) miny = ys[i];
    if (ys[i] > maxy) maxy = ys[i];
  }
  b.x0 = (int)minx - 2; if (b.x0 < 0) b.x0 = 0;
  b.x1 = (int)maxx + 2; if (b.x1 > TFT_W - 1) b.x1 = TFT_W - 1;
  b.y0 = (int)miny - 2; if (b.y0 < 0) b.y0 = 0;
  b.y1 = (int)maxy + 2; if (b.y1 > TFT_H - 1) b.y1 = TFT_H - 1;
}

inline void toLocal(int px, int py, float cx, float cy, int dir, const FishBox& b, float scale, float& u, float& v) {
  float X = dir * (px - cx) / scale;
  float Y = (py - cy) / scale;
  u = X * b.ca - Y * b.sa;
  v = X * b.sa + Y * b.ca;
}
