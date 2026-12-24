#pragma once
#include <atomic>
#include <esp_heap_caps.h>
#include "graphics.h"
#include "photo.h"

// ============================================================
// 照片级鱼体动画：一张照片贴图（photo.h，2x 超采样）→ 运行时按「脊柱波」网格变形
// 预渲染成 N 帧 RGB565+alpha 精灵（PSRAM）。细节来自照片，动感来自变形：
//   - 身体段（尾柄到头）：横向按行波侧摆，幅度向尾柄递增
//   - 尾段（尾鳍）：绕尾柄关节做随半径增大的旋转摆动（鳍膜随之甩动）
// 每帧只做坐标变换 + 查表混合（<1ms），25FPS 稳定。
// ============================================================
struct SpriteSet {
  uint16_t* rgb = nullptr;
  uint8_t*  alpha = nullptr;
  uint16_t  w = 0, h = 0, n = 0;
  uint16_t  nAnim = 0;           // 普通摆动帧数；n - nAnim 为追加的展鳍帧
  float     u0 = 0, v0 = 0, u1 = 0, v1 = 0, sc = 1.0f;
  int       built = -1;          // 已构建的鱼种（-1 未构建）
};

static SpriteSet koiSpr;
static SpriteSet bettaSpr;
static SpriteSet gobySpr;
static SpriteSet jellySpr;
static SpriteSet clownSpr;
static SpriteSet chromiSpr;
static SpriteSet anemoneSpr;
static SpriteSet coralSpr;
static SpriteSet nudiSpr;
#define SPR_ANEMONE 10
#define SPR_CORAL   11
#define SPR_CLOWN   12
#define SPR_CHROMI  13
static std::atomic<int> sprBuilding(-1);   // 正在后台构建的精灵 ID，-1 空闲

inline const char* sprName(int bid) {
  switch (bid) {
    case SP_KOI: return "koi";
    case SP_BETTA: return "betta";
    case SP_GOBY: return "goby";
    case SP_JELLY: return "jelly";
    case SPR_CLOWN: return "clown";
    case SPR_CHROMI: return "chromi";
    case SPR_ANEMONE: return "anemone";
    case SPR_CORAL: return "coral";
    case SP_NUDI: return "nudi";
  }
  return "?";
}

inline bool sprAlloc(SpriteSet& s, float u0, float v0, float u1, float v1, float sc, int n, int nAnim) {
  s.u0 = u0; s.v0 = v0; s.u1 = u1; s.v1 = v1; s.sc = sc;
  s.w = (uint16_t)((int)ceilf((u1 - u0) * sc) + 2);
  s.h = (uint16_t)((int)ceilf((v1 - v0) * sc) + 2);
  s.n = (uint16_t)n;
  s.nAnim = (uint16_t)nAnim;
  size_t npx = (size_t)s.w * s.h * n;
  s.rgb = (uint16_t*)heap_caps_malloc(npx * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  s.alpha = (uint8_t*)heap_caps_malloc(npx, MALLOC_CAP_SPIRAM);
  return s.rgb && s.alpha;
}

inline void sprFree(SpriteSet& s) {
  if (s.rgb) { free(s.rgb); s.rgb = nullptr; }
  if (s.alpha) { free(s.alpha); s.alpha = nullptr; }
  s.built = -1;
}

// ---------------- 照片贴图描述 ----------------
struct FishTex {
  const uint16_t* rgb;
  const uint8_t*  a;
  uint16_t tw, th;      // 贴图分辨率（显示尺寸的 2 倍）
  float dw, dh;         // 显示尺寸（= 本地坐标单位，1 单位 = 1 像素）
  float pPd;            // 尾柄位置：自尾尖(0)向吻端(1)；mode=1 时为伞盖下缘占全高比例
  float amp;            // 尾柄处侧摆幅度（px）；mode=1/2 为触手/枝梢摆动幅度（px）
  float th0;            // 尾梢最大摆角（rad）；mode=1/2 为横向相位差
  float cyc;            // 身体行波周数
  uint8_t mode;         // 0 鱼体脊柱波  1 水母脉动+触手摆  2 底部锚定摇曳（海葵/软珊瑚）
};

static const FishTex koiTex = {
  KOI_TEX_RGB, KOI_TEX_A, KOI_TEX_W, KOI_TEX_H, KOI_TEX_W * 0.5f, KOI_TEX_H * 0.5f,
  0.345f, 2.0f, 0.28f, 0.62f, 0
};
static const FishTex bettaTex = {
  BETTA_TEX_RGB, BETTA_TEX_A, BETTA_TEX_W, BETTA_TEX_H, BETTA_TEX_W * 0.5f, BETTA_TEX_H * 0.5f,
  0.320f, 1.2f, 0.26f, 0.70f, 0
};
static const FishTex gobyTex = {
  GOBY_TEX_RGB, GOBY_TEX_A, GOBY_TEX_W, GOBY_TEX_H, GOBY_TEX_W * 0.5f, GOBY_TEX_H * 0.5f,
  0.265f, 1.0f, 0.20f, 0.80f, 0
};
static const FishTex jellyTex = {
  JELLY_TEX_RGB, JELLY_TEX_A, JELLY_TEX_W, JELLY_TEX_H, JELLY_TEX_W * 0.5f, JELLY_TEX_H * 0.5f,
  0.400f, 6.0f, 0.05f, 0.0f, 1
};
static const FishTex clownTex = {
  CLOWN_TEX_RGB, CLOWN_TEX_A, CLOWN_TEX_W, CLOWN_TEX_H, CLOWN_TEX_W * 0.5f, CLOWN_TEX_H * 0.5f,
  0.330f, 1.7f, 0.26f, 0.70f, 0
};
static const FishTex anemoneTex = {
  ANEMONE_TEX_RGB, ANEMONE_TEX_A, ANEMONE_TEX_W, ANEMONE_TEX_H, ANEMONE_TEX_W * 0.5f, ANEMONE_TEX_H * 0.5f,
  0.0f, 3.6f, 0.05f, 0.0f, 2
};
static const FishTex coralTex = {
  CORAL_TEX_RGB, CORAL_TEX_A, CORAL_TEX_W, CORAL_TEX_H, CORAL_TEX_W * 0.5f, CORAL_TEX_H * 0.5f,
  0.0f, 3.2f, 0.05f, 0.0f, 2
};
static const FishTex nudiTex = {
  NUDI_TEX_RGB, NUDI_TEX_A, NUDI_TEX_W, NUDI_TEX_H, NUDI_TEX_W * 0.5f, NUDI_TEX_H * 0.5f,
  0.320f, 9.0f, 0.16f, 1.25f, 0     // 大幅裙摆波：受惊游泳时整片外套膜起伏
};
static const FishTex chromisTex = {
  CHROMIS_TEX_RGB, CHROMIS_TEX_A, CHROMIS_TEX_W, CHROMIS_TEX_H, CHROMIS_TEX_W * 0.5f, CHROMIS_TEX_H * 0.5f,
  0.300f, 1.0f, 0.22f, 0.85f, 0
};

// 双线性采样贴图（返回非预乘颜色 0..255 与 alpha 0..255）
inline void texSample(const FishTex& ft, float tx, float ty, float& r, float& g, float& b, float& a) {
  float fx = tx - 0.5f, fy = ty - 0.5f;
  int ix = (int)floorf(fx), iy = (int)floorf(fy);
  float ux = fx - ix, uy = fy - iy;
  float sr = 0, sg = 0, sb = 0, sa = 0;
  const int tw = ft.tw, th = ft.th;
  for (int dy = 0; dy < 2; dy++) {
    int yy = iy + dy;
    if (yy < 0 || yy >= th) continue;
    float wy = dy ? uy : 1.0f - uy;
    for (int dx = 0; dx < 2; dx++) {
      int xx = ix + dx;
      if (xx < 0 || xx >= tw) continue;
      float wt = (dx ? ux : 1.0f - ux) * wy;
      int o = yy * tw + xx;
      uint8_t aa = ft.a[o];
      if (!aa) continue;
      uint16_t c = ft.rgb[o];
      float wa = wt * aa;
      sr += ((c >> 11) & 31) * 8.2258f * wa;
      sg += ((c >> 5) & 63) * 4.0476f * wa;
      sb += (c & 31) * 8.2258f * wa;
      sa += wa;
    }
  }
  if (sa <= 0.8f) { r = g = b = a = 0.0f; return; }
  r = sr / sa; g = sg / sa; b = sb / sa; a = sa;
}

// 身体行波位移：幅度向尾柄按 q^1.5 递增，相位随 u 行进
inline float bodyD(const FishTex& ft, float u, float phase, float uTail, float W) {
  float p = (u - uTail) / W;
  float q = (ft.pPd - p) / (ft.pPd - 0.06f);
  if (q <= 0.0f) return 0.0f;
  if (q > 1.0f) q = 1.0f;
  return ft.amp * powf(q, 1.5f) * sinf(6.2831853f * ft.cyc * 2.0f * p - phase);
}

// 单点变形：输出局部坐标 (u,v) → 采样贴图
inline void warpSample(const FishTex& ft, float phase, float flare, float u, float v,
                       float& r, float& g, float& b, float& a) {
  if (ft.mode == 1) {
    // 水母：上半伞盖随 phase 收缩（横向收窄、纵向压扁），下半触手/口腕滞后摆动
    const float top = -ft.dh * 0.5f, bot = ft.dh * 0.5f;
    const float vBell = top + ft.pPd * ft.dh;
    const float vc = 0.5f * (top + vBell);
    const float c = 0.5f + 0.5f * sinf(phase);
    float su, sv;
    if (v < vBell) {
      su = u / (1.0f + 0.10f * c);
      sv = vc + (v - vc) / (1.0f + 0.07f * c);
    } else {
      float q = (v - vBell) / (bot - vBell);
      if (q < 0.0f) q = 0.0f;
      if (q > 1.0f) q = 1.0f;
      su = u + ft.amp * powf(q, 1.4f) * sinf(phase - 1.2f - 2.6f * q + u * ft.th0);
      sv = vBell + (v - vBell) / (1.0f + 0.10f * c);
    }
    texSample(ft, (su + ft.dw * 0.5f) * 2.0f, (sv + ft.dh * 0.5f) * 2.0f, r, g, b, a);
    return;
  }
  if (ft.mode == 2) {
    // 底部锚定摇曳（海葵/软珊瑚）：越靠梢部摆幅越大，各列相位错开形成波浪
    const float top = -ft.dh * 0.5f, bot = ft.dh * 0.5f;
    float q = (bot - v) / ft.dh;
    if (q < 0.0f) q = 0.0f;
    if (q > 1.0f) q = 1.0f;
    float su = u - ft.amp * powf(q, 1.6f) * sinf(phase + u * ft.th0 + q * 1.3f);
    texSample(ft, (su + ft.dw * 0.5f) * 2.0f, (v + ft.dh * 0.5f) * 2.0f, r, g, b, a);
    return;
  }
  const float uHead = ft.dw * 0.5f, uTail = -ft.dw * 0.5f;
  const float W = uHead - uTail;
  const float uPd = uTail + ft.pPd * W;
  const float rMax = ft.pPd * W;
  float su, sv;
  if (u >= uPd) {
    su = u;
    sv = v - bodyD(ft, u, phase, uTail, W);
  } else {
    float dPd = bodyD(ft, uPd, phase, uTail, W);
    float dx = u - uPd, dy = v - dPd;
    float R = sqrtf(dx * dx + dy * dy);
    if (R < 1e-4f) {
      su = u; sv = v - dPd;
    } else {
      float rr = R / rMax;
      if (rr > 1.0f) rr = 1.0f;
      float th = ft.th0 * (0.30f + 0.70f * rr) * sinf(phase - 0.9f - 2.2f * rr);
      float al = atan2f(dy, dx) - th;
      su = uPd + R * cosf(al);
      sv = dPd + R * sinf(al);
      if (flare > 0.0f) sv = dPd + (sv - dPd) / (1.0f + 0.24f * flare);   // 展鳍：尾鳍膜向外张开
    }
  }
  texSample(ft, (su + ft.dw * 0.5f) * 2.0f, (sv + ft.dh * 0.5f) * 2.0f, r, g, b, a);
}

// 通用构建：nAnim 个摆动相位帧（k=0..nAnim-1），nFlare>0 时再追加 nFlare 个展鳍相位帧
inline bool buildFishSprites(SpriteSet& s, const FishTex& ft, int species, int nAnim, int nFlare,
                             float u0, float v0, float u1, float v1, float sc, uint32_t timeoutMs) {
  if (s.built == species) return true;
  int expect = -1;
  if (!sprBuilding.compare_exchange_strong(expect, species)) {
    uint32_t t0 = millis();
    while (sprBuilding.load() != -1) { delay(15); }
    if (s.built == species) return true;
    if (millis() - t0 > timeoutMs) return false;
    return buildFishSprites(s, ft, species, nAnim, nFlare, u0, v0, u1, v1, sc, timeoutMs);
  }
  sprFree(s);
  int n = nAnim + nFlare;
  if (!sprAlloc(s, u0, v0, u1, v1, sc, n, nAnim)) { sprBuilding.store(-1); return false; }
  uint32_t t0 = millis();
  size_t plane = (size_t)s.w * s.h;
  for (int k = 0; k < n; k++) {
    bool flareFrame = (k >= nAnim);
    float phase = flareFrame ? ((k - nAnim) * (6.2831853f / (float)nFlare)) : (k * (6.2831853f / (float)nAnim));
    float flare = flareFrame ? 1.0f : 0.0f;
    uint16_t* dstR = s.rgb + (size_t)k * plane;
    uint8_t*  dstA = s.alpha + (size_t)k * plane;
    // 自适应超采样：精灵像素覆盖的贴图面积越大采样点越多，缩小后仍无摩尔纹
    // 展鳍帧只做缓慢摆动，用 2x2 采样省一半预热时间
    const int ns = flareFrame ? 2 : ((ft.mode == 0 && s.sc < 0.90f) ? 3 : 2);
    const float invNs = 1.0f / ns;
    const float invArea = invNs * invNs;
    for (int j = 0; j < s.h; j++) {
      if ((j & 7) == 0) vTaskDelay(1);   // 让出 CPU，避免触发看门狗
      float v = s.v0 + (j + 0.5f) / s.sc;
      for (int i = 0; i < s.w; i++) {
        float u = s.u0 + (i + 0.5f) / s.sc;
        float sr = 0, sg = 0, sb = 0, sa = 0;
        for (int sy = 0; sy < ns; sy++) {
          float dv = (((float)sy + 0.5f) * invNs - 0.5f) / s.sc;
          for (int sx = 0; sx < ns; sx++) {
            float du = (((float)sx + 0.5f) * invNs - 0.5f) / s.sc;
            float r, g, b, a;
            warpSample(ft, phase, flare, u + du, v + dv, r, g, b, a);
            if (a > 0.0f) { sr += r * a; sg += g * a; sb += b * a; sa += a; }
          }
        }
        if (sa <= 0.5f) {
          dstA[j * s.w + i] = 0;
          dstR[j * s.w + i] = 0;
        } else {
          float a = sa * invArea;
          int ia = (int)(a + 0.5f); if (ia > 255) ia = 255;
          dstA[j * s.w + i] = (uint8_t)ia;
          dstR[j * s.w + i] = C565((uint8_t)(sr / sa + 0.5f), (uint8_t)(sg / sa + 0.5f), (uint8_t)(sb / sa + 0.5f));
        }
      }
    }
  }
  s.built = species;
  sprBuilding.store(-1);
  Serial.printf("sprites %s %ux%u x%u = %u KB, %lu ms\n", sprName(species),
                s.w, s.h, s.n, (unsigned)(plane * s.n * 3 / 1024), (unsigned long)(millis() - t0));
  return true;
}

// 精灵包围盒（来自原型脚本对全部相位的并集统计）
inline bool buildKoiSprites() {
  return buildFishSprites(koiSpr, koiTex, SP_KOI, KOI_SPR_N, 0, -65.0f, -34.0f, 60.0f, 41.0f, KOI_SCALE, 15000);
}
inline bool buildBettaSprites() {
  return buildFishSprites(bettaSpr, bettaTex, SP_BETTA, BETTA_SPR_N, BETTA_SPR_FLARE, -62.0f, -73.0f, 58.0f, 72.0f, BETTA_SCALE, 20000);
}
inline bool buildGobySprites() {
  return buildFishSprites(gobySpr, gobyTex, SP_GOBY, GOBY_SPR_N, 0, -58.0f, -33.0f, 56.0f, 33.0f, GOBY_SCALE, 10000);
}
inline bool buildJellySprites() {
  return buildFishSprites(jellySpr, jellyTex, SP_JELLY, JELLY_SPR_N, 0, -35.0f, -60.0f, 35.0f, 65.0f, JELLY_SCALE, 20000);
}
inline bool buildClownSprites() {
  return buildFishSprites(clownSpr, clownTex, SPR_CLOWN, CLOWN_SPR_N, 0, -52.0f, -28.0f, 52.0f, 28.0f, CLOWN_SCALE, 15000);
}
inline bool buildChromiSprites() {
  return buildFishSprites(chromiSpr, chromisTex, SPR_CHROMI, CHROMI_SPR_N, 0, -37.0f, -18.0f, 37.0f, 20.0f, CHROMI_SCALE, 10000);
}
inline bool buildAnemoneSprites() {
  return buildFishSprites(anemoneSpr, anemoneTex, SPR_ANEMONE, ANEMONE_SPR_N, 0, -48.0f, -48.0f, 49.0f, 51.0f, ANEMONE_SCALE, 12000);
}
inline bool buildNudiSprites() {
  return buildFishSprites(nudiSpr, nudiTex, SP_NUDI, NUDI_SPR_N, 0, -60.0f, -36.0f, 60.0f, 36.0f, NUDI_SCALE, 18000);
}
inline bool buildCoralSprites() {
  return buildFishSprites(coralSpr, coralTex, SPR_CORAL, CORAL_SPR_N, 0, -44.0f, -35.0f, 42.0f, 43.0f, CORAL_SCALE, 12000);
}

// 把第 k 帧精灵按 (cx,cy,dir,pitch) 合成到帧缓冲
// 坐标按行/列增量递推（无逐像素除法），单帧 ~1-2ms
inline void blitSprite(const SpriteSet& s, int k, float cx, float cy, int dir, float pitch) {
  if (!s.rgb || !s.alpha) return;
  if (k < 0 || k >= s.n) return;
  FishBox b;
  fishBox(cx, cy, dir, s.sc, pitch, s.u0, s.u1, s.v0, s.v1, b);
  markDirty(b.x0, b.y0, b.x1, b.y1);
  size_t plane = (size_t)s.w * s.h;
  const uint16_t* rgb = s.rgb + (size_t)k * plane;
  const uint8_t*  al  = s.alpha + (size_t)k * plane;
  const float ca = cosf(pitch), sa = sinf(pitch);
  const float du = dir * ca, dv = dir * sa;          // 每 +1 px 的 i/j 增量
  const float u0sc = s.u0 * s.sc, v0sc = s.v0 * s.sc;
  const int iw = s.w, ih = s.h;
  for (int py = b.y0; py <= b.y1; py++) {
    float by = (float)(py - cy);
    float bx0 = (float)(dir * (b.x0 - cx));
    float iu = bx0 * ca - by * sa - u0sc;
    float iv = bx0 * sa + by * ca - v0sc;
    for (int px = b.x0; px <= b.x1; px++, iu += du, iv += dv) {
      int i = (int)iu, j = (int)iv;
      if ((unsigned)i < (unsigned)iw && (unsigned)j < (unsigned)ih) {
        int idx = j * iw + i;
        uint8_t a = al[idx];
        if (a) putPx565(px, py, rgb[idx], a);
      }
    }
  }
}

// 吞食张嘴：精灵为闭口姿态，张嘴时在嘴部位置叠加口腔椭圆（本地坐标：原点为鱼体中心，+u 朝头）
inline void drawKoiGape(float cx, float cy, int dir, float pitch, float gape) {
  const float sc = koiSpr.sc;
  float ca = cosf(pitch), sa = sinf(pitch);
  float u = (KOI_MOUTH_U + 0.9f * gape) * sc, v = (KOI_MOUTH_V + 0.7f * gape) * sc;
  float mx = cx + dir * (u * ca + v * sa);
  float my = cy + (-u * sa + v * ca);
  float r1 = (2.6f * gape + 0.8f) * sc, r2 = (2.8f * gape + 0.7f) * sc;
  int x0 = (int)(mx - r1 - 1), x1 = (int)(mx + r1 + 1);
  int y0 = (int)(my - r2 - 1), y1 = (int)(my + r2 + 1);
  for (int py = y0; py <= y1; py++)
    for (int px = x0; px <= x1; px++) {
      float a1 = ellA((float)px, (float)py, mx, my, r1, r2, 1.0f);
      if (a1 > 0.004f) putPx(px, py, 226, 182, 176, a1 * 0.95f);
      float a2 = ellA((float)px, (float)py, mx + dir * 0.4f, my + 0.3f, r1 * 0.78f, r2 * 0.80f, 1.0f);
      if (a2 > 0.004f) putPx(px, py, 122, 66, 70, a2 * 0.93f);
    }
}

inline void drawBettaGape(float cx, float cy, int dir, float pitch, float gape) {
  const float sc = bettaSpr.sc;
  float ca = cosf(pitch), sa = sinf(pitch);
  float u = (BETTA_MOUTH_U + 1.6f * gape) * sc, v = BETTA_MOUTH_V * sc;
  float mx = cx + dir * (u * ca + v * sa);
  float my = cy + (-u * sa + v * ca);
  float r1 = (2.9f * gape + 0.5f) * sc, r2 = (3.2f * gape + 0.4f) * sc;
  int x0 = (int)(mx - r1 - 1), x1 = (int)(mx + r1 + 1);
  int y0 = (int)(my - r2 - 1), y1 = (int)(my + r2 + 1);
  for (int py = y0; py <= y1; py++)
    for (int px = x0; px <= x1; px++) {
      float a1 = ellA((float)px, (float)py, mx, my, r1, r2, 1.0f);
      if (a1 > 0.004f) putPx(px, py, 214, 168, 166, a1 * 0.95f);
      float a2 = ellA((float)px, (float)py, mx + dir * 0.4f, my + 0.3f, r1 * 0.78f, r2 * 0.80f, 1.0f);
      if (a2 > 0.004f) putPx(px, py, 86, 34, 52, a2 * 0.92f);
    }
}

inline void drawKoiSprite(float cx, float cy, int dir, float pitch, float clock, float gape, float excite) {
  if (koiSpr.built != SP_KOI && !buildKoiSprites()) return;
  int k = (int)(clock * KOI_SPR_N / 6.2831853f) % KOI_SPR_N;
  if (k < 0) k += KOI_SPR_N;
  blitSprite(koiSpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) drawKoiGape(cx, cy, dir, pitch, gape);
}

inline void drawBettaSprite(float cx, float cy, int dir, float pitch, float clock, float flare, float gape) {
  if (bettaSpr.built != SP_BETTA && !buildBettaSprites()) return;
  int k;
  int nf = (int)bettaSpr.n - (int)bettaSpr.nAnim;
  if (flare > 0.35f && nf > 0) {
    // 展鳍：在展鳍相位帧里循环，尾鳍仍在缓慢摆动，不再定格成一张静图
    k = bettaSpr.nAnim + ((int)(clock * nf / 6.2831853f) % nf);
  } else {
    k = (int)(clock * bettaSpr.nAnim / 6.2831853f) % bettaSpr.nAnim;
  }
  if (k < 0) k += bettaSpr.n;
  blitSprite(bettaSpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) drawBettaGape(cx, cy, dir, pitch, gape);
}

inline void drawGobySprite(float cx, float cy, int dir, float pitch, float clock, float gape, float blink) {
  if (gobySpr.built != SP_GOBY && !buildGobySprites()) return;
  int k = (int)(clock * GOBY_SPR_N / 6.2831853f) % GOBY_SPR_N;
  if (k < 0) k += GOBY_SPR_N;
  blitSprite(gobySpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) {
    const float sc = gobySpr.sc;
    float ca = cosf(pitch), sa = sinf(pitch);
    float u = (GOBY_MOUTH_U + 1.2f * gape) * sc, v = GOBY_MOUTH_V * sc;
    float mx = cx + dir * (u * ca + v * sa);
    float my = cy + (-u * sa + v * ca);
    float r1 = (2.8f * gape + 0.6f) * sc, r2 = (3.2f * gape + 0.5f) * sc;
    for (int py = (int)(my - r2 - 1); py <= (int)(my + r2 + 1); py++)
      for (int px = (int)(mx - r1 - 1); px <= (int)(mx + r1 + 1); px++) {
        float a1 = ellA((float)px, (float)py, mx, my, r1, r2, 1.0f);
        if (a1 > 0.004f) putPx(px, py, 250, 190, 96, a1 * 0.95f);
        float a2 = ellA((float)px, (float)py, mx + dir * 0.4f, my + 0.3f, r1 * 0.76f, r2 * 0.79f, 1.0f);
        if (a2 > 0.004f) putPx(px, py, 96, 48, 26, a2 * 0.90f);
      }
  }
}

// 通用张嘴口腔（位置与半径由调用方按鱼种 SCALE 换算）
inline void drawGapeAt(float cx, float cy, int dir, float pitch, float u, float v, float r1, float r2,
                       float cr, float cg, float cb, float ir, float ig, float ib, float gape) {
  float ca = cosf(pitch), sa = sinf(pitch);
  float mx = cx + dir * (u * ca + v * sa);
  float my = cy + (-u * sa + v * ca);
  int x0 = (int)(mx - r1 - 1), x1 = (int)(mx + r1 + 1);
  int y0 = (int)(my - r2 - 1), y1 = (int)(my + r2 + 1);
  for (int py = y0; py <= y1; py++)
    for (int px = x0; px <= x1; px++) {
      float a1 = ellA((float)px, (float)py, mx, my, r1, r2, 1.0f);
      if (a1 > 0.004f) putPx(px, py, cr, cg, cb, a1 * 0.95f);
      float a2 = ellA((float)px, (float)py, mx + dir * 0.4f, my + 0.3f, r1 * 0.78f, r2 * 0.80f, 1.0f);
      if (a2 > 0.004f) putPx(px, py, ir, ig, ib, a2 * 0.92f);
    }
}

// 夜光水母：伞盖后方两层柔光光晕（随脉动呼吸、受惊/进食时增强）+ 精灵
inline void drawJellySprite(float cx, float cy, float pitch, float clock, float glow) {
  if (jellySpr.built != SP_JELLY && !buildJellySprites()) return;
  float c = 0.5f + 0.5f * sinf(clock);
  float a = 0.085f + 0.06f * c + 0.20f * glow;
  float bellY = cy + (JELLY_MOUTH_V * JELLY_SCALE) * cosf(pitch);
  drawGlow(cx, bellY, 40.0f + 5.0f * c + 10.0f * glow, 34.0f + 4.0f * c + 8.0f * glow, 96, 206, 255, a);
  drawGlow(cx, bellY - 4.0f, 26.0f, 22.0f, 170, 196, 255, a * 0.55f);
  if (jellySpr.built != SP_JELLY) return;   // 光晕已画，精灵还在构建则只显示荧光
  int k = (int)(clock * JELLY_SPR_N / 6.2831853f) % JELLY_SPR_N;
  if (k < 0) k += JELLY_SPR_N;
  blitSprite(jellySpr, k, cx, cy, 1, pitch);
}

inline void drawClownSprite(float cx, float cy, int dir, float pitch, float clock, float gape) {
  if (clownSpr.built != SPR_CLOWN && !buildClownSprites()) return;
  int k = (int)(clock * CLOWN_SPR_N / 6.2831853f) % CLOWN_SPR_N;
  if (k < 0) k += CLOWN_SPR_N;
  blitSprite(clownSpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) {
    const float sc = clownSpr.sc;
    drawGapeAt(cx, cy, dir, pitch, (CLOWN_MOUTH_U + 0.9f * gape) * sc, CLOWN_MOUTH_V * sc,
               (2.3f * gape + 0.7f) * sc, (2.5f * gape + 0.6f) * sc,
               246, 182, 152, 148, 58, 40, gape);
  }
}

inline void drawChromiSprite(float cx, float cy, int dir, float pitch, float clock, float gape) {
  if (chromiSpr.built != SPR_CHROMI && !buildChromiSprites()) return;
  int k = (int)(clock * CHROMI_SPR_N / 6.2831853f) % CHROMI_SPR_N;
  if (k < 0) k += CHROMI_SPR_N;
  blitSprite(chromiSpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) {
    const float sc = chromiSpr.sc;
    drawGapeAt(cx, cy, dir, pitch, (CHROMI_MOUTH_U + 0.9f * gape) * sc, CHROMI_MOUTH_V * sc,
               (1.7f * gape + 0.5f) * sc, (1.9f * gape + 0.4f) * sc,
               238, 222, 176, 96, 72, 44, gape);
  }
}

// 舞娘海蛞蝓：受惊展裙游泳时加一圈暖红柔光 + 精灵（mode=0 脊柱波做裙摆起伏）
inline void drawNudiSprite(float cx, float cy, int dir, float pitch, float clock, float glow, float gape) {
  if (nudiSpr.built != SP_NUDI && !buildNudiSprites()) return;
  if (glow > 0.02f)
    drawGlow(cx, cy, 66.0f + 8.0f * glow, 34.0f + 6.0f * glow, 255, 132, 96, 0.14f * glow);
  int k = (int)(clock * NUDI_SPR_N / 6.2831853f) % NUDI_SPR_N;
  if (k < 0) k += NUDI_SPR_N;
  blitSprite(nudiSpr, k, cx, cy, dir, pitch);
  if (gape > 0.05f) {
    const float sc = nudiSpr.sc;
    drawGapeAt(cx, cy, dir, pitch, (NUDI_MOUTH_U + 0.9f * gape) * sc, NUDI_MOUTH_V * sc,
               (2.0f * gape + 0.6f) * sc, (1.8f * gape + 0.5f) * sc,
               246, 206, 182, 136, 46, 48, gape);
  }
}

// 摇曳装饰（海葵/软珊瑚）：固定位置、按相位循环帧
inline void drawSwaySprite(const SpriteSet& s, float cx, float cy, float clock, int nf) {
  if (!s.rgb || !s.alpha) return;
  int k = (int)(clock * nf / 6.2831853f) % nf;
  if (k < 0) k += nf;
  blitSprite(s, k, cx, cy, 1, 0.0f);
}

// 后台（core0）预热全部鱼种与装饰精灵，避免切换时阻塞等待
inline void startSpriteWarmup() {
  xTaskCreatePinnedToCore([](void*) {
    if (koiSpr.built != SP_KOI) buildKoiSprites();
    if (bettaSpr.built != SP_BETTA) buildBettaSprites();
    if (gobySpr.built != SP_GOBY) buildGobySprites();
    if (jellySpr.built != SP_JELLY) buildJellySprites();
    if (clownSpr.built != SPR_CLOWN) buildClownSprites();
    if (chromiSpr.built != SPR_CHROMI) buildChromiSprites();
    if (anemoneSpr.built != SPR_ANEMONE) buildAnemoneSprites();
    if (coralSpr.built != SPR_CORAL) buildCoralSprites();
    if (nudiSpr.built != SP_NUDI) buildNudiSprites();
    vTaskDelete(NULL);
  }, "sprwarm", 8192, nullptr, 1, nullptr, 0);
}
