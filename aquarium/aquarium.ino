/*
  赛博鱼缸 CyberAquarium —— 写实风像素水族箱（伪全息）
  硬件：ESP32-S3-N16R8 + 1.54寸 ST7789 240x240 + 30mm 分光棱镜
  接线：与 Pocket Reef / CyberSheep / CyberIsland 完全一致的 8 针（见 config.h）

  六种选择，可在手机上随时切换（三套场景主题：淡水 / 深海 / 珊瑚礁）：
    1) 白蝴蝶鲤：温和，中上层缓慢巡游，浮水鱼粮撒在水面，抬头到水面一口口吞；
                  «逗它一下» 会兴奋地高速摆尾巡游并吐泡泡。
    2) 泰国斗鱼：半月大尾蓝底红边，浮在水面；吃斗鱼颗粒，吃完/逗它会张鳍展鳃示威，
                 每隔十几秒浮到水面换一口气（迷鳃鱼习性）。
    3) 黄金虾虎：黄身冰蓝斑点，底栖，用胸鳍支在沙上；会低头拱沙、短距离蹦跳；
                 吃沉底虾粮，沉到沙面后快速蹦过去一口吞掉。
    4) 夜光水母：深暗海水中悬浮，伞盖脉动收缩推进、触手滞后飘摆并透出青蓝荧光；
                  投喂浮游生物时伞盖对准光点滤食，「逗它一下」会加快脉动、荧光大盛。
    5) 小丑鱼与珊瑚礁：海葵与软珊瑚在缸底随流摇曳，一对小丑鱼守着海葵结伴巡游，
               三只蓝绿光鳃鱼绕珊瑚丛上方结群环游；吃浮水薄片，两条小丑鱼轮流游到水面吞下；
               «逗它一下» 小丑鱼一起躲回海葵两侧触手里，光鳃鱼同时加速收拢绕礁环游。

    6) 叶羊海蛞蝓：珊瑚礁浅水藻丛里的小型裸鳃类（叶羊/小绵羊海蛞蝓），背部长满小绿叶状的露鳃、
                头顶两根紫蓝羊角嗅角；平时贴着礁石与沙面缓缓爬行、偶尔离底游到全缸；
                绿藻片沉底后爬过去刮食，«逗它一下» 会受惊离底，背着绿叶般的露鳃快速游遍整缸并透出青绿柔光。

  互动：手机网页（选鱼种 / 投喂 / 逗它一下 / 气泡开关）；BOOT 短按投喂，长按切换鱼种。
  投喂与逗弄瞬间有涟漪、水花粒子与 HUD 互动提示标记；兴奋动作幅度较 V1.3 明显加大。
  画面：整帧内存缓冲 + 30MHz 一次整屏推送 + 固定 25 FPS；静态背景预渲染到 PSRAM，逐帧叠加动态元素。
*/
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <esp_heap_caps.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "config.h"
#include "canvas.h"
#include "graphics.h"
#include "sprite.h"
#include "web.h"

Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
FrameCanvas g(TFT_W, TFT_H);
WebServer server(80);
Preferences prefs;
State st;

Particle particles[MAX_PARTICLES];
RippleFx ripples[MAX_RIPPLES];

struct Pellet {
  bool  on;
  bool  landed;
  uint8_t kind;        // 0 蝴蝶鲤浮粮 1 斗鱼颗粒 2 虾虎沉底虾粮
  float x0, x, y, landY, vy, seed;
};
Pellet pellets[MAX_PELLETS];

// ---------------- 运行期状态 ----------------
uint32_t lastFrameMs = 0;

// 蝴蝶鲤
float kx = 120, ky = 108, kpitch = 0.04f, ktx = 120, kty = 100;
int   kdir = 1;
float kClock = 0;
float kSpeed = 0;
uint32_t kNextWander = 0, kGulpStart = 0, kExciteStart = 0;
bool  kEating = false;
int   kLock = -1, kAppDir = 1;      // 锁定的浮粮索引与接近方向（喂食期间不换目标，避免左右来回翻转）
float kExTheta = 0, kExRho = 1.0f;  // 兴奋绕游时在椭圆轨道上的相位与径向收缩
bool  kFeedPrev = false;

// 泰国斗鱼
float bx = 132, by = 108, bpitch = 0.02f, btx = 132, bty = 104;
int   bdir = 1;
float bClock = 0, bFlare = 0, bSpeed = 0;
uint32_t bNextWander = 0, bGulpStart = 0, bFlareUntil = 0, bNextAir = 0;
bool  bEating = false;
bool  bAirMode = false;
uint32_t bAirGulpStart = 0;
int   bLock = -1, bAppDir = 1;
bool  bFeedPrev = false;

// 黄金虾虎
float gx = 118, gy = GOBY_PERCH_Y;
int   gdir = 1;
float gpitch = 0.08f;
float gClock = 0;
uint8_t gState = 0;          // 0 歇息 1 蹦跳 2 拱沙 3 奔向食物 4 吞咽 5 满足摆尾
uint32_t gStateStart = 0, gStateDur = 0;
float gFromX = 118, gToX = 118;
uint32_t gNextHop = 0, gNextSift = 0, gGulpStart = 0, gHappyStart = 0, gBlinkStart = 0, gNextBlink = 0;
bool  gSifting = false;
int   gHopSeed = 0;
float gHopPh = 0;            // 赶路小跳的连续相位（3Hz，逐帧累加，避免 25fps 下混叠乱跳）

// 夜光水母（左右对称，不镜像；靠俯仰随水流倾斜）
float jx = 120, jy = 104, jpitch = 0.0f, jvx = 0, jvy = 0;
float jWanderX = 120, jWanderY = 104;
float jClock = 0, jGlow = 0;
uint32_t jNextWander = 0, jGulpStart = 0, jExciteStart = 0;
int   jLock = -1;
bool  jFeedPrev = false;

// 小丑鱼与珊瑚礁：小鱼的通用状态
struct PetFish {
  float x, y, pitch, tx, ty, clock, speed;
  int dir, lock, appDir;
  uint32_t gulpStart, nextWander;
  bool feedPrev;
  float exTheta, exRho;
};
PetFish cf[2];                      // 一对小丑鱼（守着海葵、吃浮水薄片）
uint32_t cExciteStart = 0;
PetFish rf[REEF_FISH_N];            // 三只蓝绿光鳃鱼（绕礁结群环游，不受食物影响）
uint32_t rExciteStart = 0;
float anClock = 0, coClock = 0;     // 海葵 / 软珊瑚摇曳相位

// 叶羊海蛞蝓：贴底爬行 / 受惊离底游动 / 兴奋快速游动
float nx = 120, ny = NUDI_CRAWL_Y, npitch = 0.0f, ntx = 140, nty = NUDI_CRAWL_Y;
int   ndir = 1, nLock = -1, nAppDir = 1;
float nClock = 0, nSpeed = 0, nGlow = 0, nSwim = 0, nExTheta = 0, nExRho = 1.0f;
uint32_t nNextWander = 0, nGulpStart = 0, nExciteStart = 0;
bool  nFeedPrev = false;

// 函数声明
void saveState();
void resetReefSchool();
void updateNudi(uint32_t ms, float dt);
void spawnFeed();
void triggerTease();

// ============================================================
// 存档与离线衰减
// ============================================================
void defaultState() {
  memset(&st, 0, sizeof(st));
  st.magic = STATE_MAGIC;
  st.species = SP_KOI;
  st.bubbles = 1;
  st.feedCount = 0;
  st.hunger = 74;
  st.happy = 78;
}

void saveState() {
  prefs.begin("aqua", false);
  prefs.putBytes("st", &st, sizeof(st));
  prefs.end();
}

void loadState() {
  prefs.begin("aqua", true);
  size_t n = prefs.getBytes("st", &st, sizeof(st));
  prefs.end();
  if (n != sizeof(st) || st.magic != STATE_MAGIC) {
    defaultState();
    saveState();
  }
  if (st.species >= SPECIES_COUNT) st.species = SP_KOI;
  st.hunger = constrain(st.hunger, 0.0f, 100.0f);
  st.happy = constrain(st.happy, 0.0f, 100.0f);
}

// ============================================================
// 食物：按鱼种给对应饲料
// ============================================================
void spawnRipple(float x, float y, float r0, uint32_t dur) {
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].on) {
      ripples[i].on = true;
      ripples[i].x = x; ripples[i].y = y; ripples[i].born = millis();
      ripples[i].r0 = r0; ripples[i].dur = dur;
      return;
    }
  }
}

// ============================================================
// 互动特效层：投喂 / 逗它一下的瞬间给出明显的水花、涟漪与 HUD 提示标记
// ============================================================
uint32_t fxToastUntil = 0;
int fxToastKind = 0;          // 1 投喂 2 逗它一下

void interactionBurst(float x, float y, int kind) {
  uint32_t ms = millis();
  fxToastUntil = ms + 1500;
  fxToastKind = kind;
  spawnRipple(x, y, kind == 1 ? 9.0f : 14.0f, 1000);
  spawnRipple(x, y, kind == 1 ? 3.0f : 6.0f, 700);
  int n = kind == 1 ? 6 : 12;
  for (int k = 0; k < n; k++) {
    float ang = k * 6.2831853f / n;
    float sp = kind == 1 ? 0.8f : 1.6f;
    spawnParticle(x + cosf(ang) * 3.0f, y + sinf(ang) * 3.0f,
                  cosf(ang) * sp, sinf(ang) * sp - 0.3f, 0.006f,
                  random(18, 34), 210, 240, 250, true, (uint8_t)(1 + (k % 2)));
  }
}

void spawnFeed() {
  int kind = st.species;
  int n = 3;
  for (int i = 0; i < n; i++) {
    int slot = -1;
    for (int k = 0; k < MAX_PELLETS; k++) if (!pellets[k].on) { slot = k; break; }
    if (slot < 0) break;
    Pellet& p = pellets[slot];
    p.on = true;
    p.landed = false;
    p.kind = (uint8_t)kind;
    // 落点限制在中间区域：给鱼留出「站到颗粒一侧再抬头张嘴」的站位空间
    int ax0 = 86, ax1 = 155;
    if (kind == SP_BETTA) { ax0 = 106; ax1 = 159; }
    else if (kind == SP_GOBY) { ax0 = 70; ax1 = 167; }
    else if (kind == SP_JELLY) { ax0 = 64; ax1 = 176; }
    else if (kind == SP_REEF) { ax0 = 92; ax1 = 150; }
    else if (kind == SP_NUDI) { ax0 = 66; ax1 = 174; }
    p.x0 = random(ax0, ax1);
    p.x = p.x0;
    p.seed = random(0, 628) / 100.0f;
    if (kind == SP_GOBY || kind == SP_NUDI) {
      p.y = 14 + i * 5;
      p.vy = (kind == SP_NUDI ? 15 : 20) + random(0, 8);
      p.landY = (kind == SP_NUDI) ? sandLine(p.x) - 9.0f : sandLine(p.x) - 2.0f;  // 海蛞蝓嘴位低，饵料略抬高才够得到
    } else if (kind == SP_JELLY) {
      // 浮游生物：悬在鱼缸中层缓慢下沉，随水流轻摆
      p.y = 30 + i * 10 + random(0, 8);
      p.vy = 5.5f + random(0, 4);
      p.landY = 0;
    } else {
      p.y = 13;
      p.vy = 0;
      p.landY = 13;                 // 浮水薄片：漂在水面
      spawnRipple(p.x, 14, 5, 900);
    }
  }
  interactionBurst(120.0f, 16.0f, 1);
  st.feedCount++;
  saveState();
}

// ============================================================
// 「逗它一下」：每种鱼展示真实习性动作
// ============================================================
void triggerTease() {
  uint32_t ms = millis();
  float fx = 120.0f, fy = 110.0f;
  if (st.species == SP_KOI) { fx = kx; fy = ky; }
  else if (st.species == SP_BETTA) { fx = bx; fy = by; }
  else if (st.species == SP_GOBY) { fx = gx; fy = gy - 6.0f; }
  else if (st.species == SP_JELLY) { fx = jx; fy = jy; }
  else if (st.species == SP_REEF) { fx = REEF_CX; fy = REEF_CY; }
  else if (st.species == SP_NUDI) { fx = nx; fy = ny; }
  interactionBurst(fx, fy, 2);
  if (st.species == SP_KOI) {
    // 兴奋：从当前位置投影到椭圆轨道，沿轨道匀速绕游（不再追一个比鱼快的动态目标）
    kExciteStart = ms;
    kNextWander = 0;
    kLock = -1;
    float ex = (kx - KOI_EX_CX) / KOI_EX_RX, ey = (ky - KOI_EX_CY) / KOI_EX_RY;
    kExTheta = atan2f(ey, ex);
    kExRho = clampf(sqrtf(ex * ex + ey * ey), 0.28f, 1.30f);
  } else if (st.species == SP_BETTA) {
    bFlareUntil = ms + 3600;
  } else if (st.species == SP_JELLY) {
    // 水母：受惊/兴奋，加快脉动并强烈发光
    jExciteStart = ms;
    jNextWander = 0;
    jLock = -1;
  } else if (st.species == SP_REEF) {
    // 小丑鱼与珊瑚礁：一对小丑鱼躲回海葵两侧触手里悬停急摆尾，光鳃鱼同时加速收拢绕礁快游
    cExciteStart = ms;
    rExciteStart = ms;
    for (int i = 0; i < 2; i++) { cf[i].lock = -1; cf[i].nextWander = 0; }
    for (int i = 0; i < REEF_FISH_N; i++) {
      float ex = (rf[i].x - REEF_CX) / REEF_EX_RX, ey = (rf[i].y - REEF_CY) / REEF_EX_RY;
      rf[i].exTheta = atan2f(ey, ex);
      rf[i].exRho = clampf(sqrtf(ex * ex + ey * ey), 0.55f, 1.25f);
    }
  } else if (st.species == SP_NUDI) {
    // 叶羊海蛞蝓：受惊离底，背着绿叶般的露鳃快速游遍全缸
    nExciteStart = ms;
    nLock = -1;
    float ex = (nx - 120.0f) / 84.0f, ey = (ny - 120.0f) / 62.0f;
    nExTheta = atan2f(ey, ex);
    nExRho = clampf(sqrtf(ex * ex + ey * ey), 0.35f, 1.20f);
    nNextWander = 0;
  } else {
    // 虾虎：连跳两下并扬起细沙
    if (gState == 0 || gState == 2) {
      gState = 1;
      gStateStart = ms;
      gStateDur = GOBY_HOP_MS;
      gFromX = gx;
      float nx = gx + (gdir > 0 ? 34 : -34);
      if (nx > GOBY_MAXX) { nx = gx - 34; gdir = -1; }
      if (nx < GOBY_MINX) { nx = gx + 34; gdir = 1; }
      gToX = nx;
      gdir = (nx >= gx) ? 1 : -1;
      gHopSeed++;
    }
  }
  st.happy = min(100.0f, st.happy + 5.0f);
  saveState();
}

// ============================================================
// 吞食嘴型
// ============================================================
inline float gapeFrom(uint32_t start, uint32_t ms) {
  if (start == 0) return 0;
  uint32_t el = ms - start;
  if (el >= GULP_MS) return 0;
  float p = el / (float)GULP_MS;
  if (p < 0.25f) return p / 0.25f;
  if (p < 0.62f) return 1.0f;
  return (1.0f - p) / 0.38f;
}

inline bool gulpActive(uint32_t start, uint32_t ms) {
  return start != 0 && (ms - start) < GULP_MS;
}

// 吃掉某颗粒
void eatPellet(int idx, uint32_t ms) {
  Pellet& p = pellets[idx];
  float px = p.x, py = p.y;
  p.on = false;
  st.hunger = min(100.0f, st.hunger + 18.0f);
  st.happy = min(100.0f, st.happy + 6.0f);
  if (p.kind == SP_GOBY || p.kind == SP_NUDI) {
    // 沙面上一小口：扬起细沙
    for (int k = 0; k < 6; k++)
      spawnParticle(px + random(-3, 4), py - 1, random(-14, 15) / 10.0f, random(-16, -4) / 10.0f, 0.035f,
                    random(14, 24), 228, 208, 160, false, (uint8_t)1);
  } else if (p.kind == SP_JELLY) {
    // 滤食浮游：一圈荧光微粒被伞盖吸入
    for (int k = 0; k < 5; k++)
      spawnParticle(px + random(-4, 5), py + random(-4, 5), random(-8, 9) / 10.0f, random(-9, 4) / 10.0f, -0.002f,
                    random(16, 28), 150, 236, 255, false, (uint8_t)1);
  } else {
    // 水面：涟漪 + 气泡
    spawnRipple(px, 14, 4, 1100);
    for (int k = 0; k < 3; k++)
      spawnParticle(px + random(-5, 6), 16, 0, random(-18, -9) / 10.0f, -0.004f, random(20, 34), 220, 244, 252, true, (uint8_t)(1 + (k % 2)));
  }
  st.feedCount++;
}

// ============================================================
// 食物更新
// ============================================================
void updatePellets(uint32_t ms, float dt) {
  float t = ms / 1000.0f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on) continue;
    if (p.kind == SP_GOBY || p.kind == SP_NUDI) {
      if (!p.landed) {
        p.y += p.vy * dt;
        p.x = p.x0 + sinf(t * 2.0f + p.seed) * 2.4f;
        if (p.y >= p.landY) {
          p.y = p.landY;
          p.landed = true;
          // 落底轻尘
          for (int k = 0; k < 3; k++)
            spawnParticle(p.x + random(-2, 3), p.y + 1, random(-8, 9) / 10.0f, random(-8, -2) / 10.0f, 0.02f,
                          random(8, 16), 226, 206, 160, false, (uint8_t)1);
        }
      }
    } else if (p.kind == SP_JELLY) {
      p.x = p.x0 + sinf(t * 1.05f + p.seed) * 5.5f;
      p.y += p.vy * dt;
      if (p.y > 190.0f) p.on = false;
    } else {
      p.y = 13.0f + 0.7f * sinf(t * 2.4f + p.seed);
    }
  }
}

int nearestPellet(float x, uint8_t kind, bool onlyLanded) {
  int best = -1;
  float bd = 1e9f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind != kind) continue;
    if (onlyLanded && !p.landed) continue;
    float d = fabsf(p.x - x);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

bool anyPellet(uint8_t kind) { return nearestPellet(120, kind, false) >= 0; }
int  anyPelletIdx(uint8_t kind) {
  for (int i = 0; i < MAX_PELLETS; i++)
    if (pellets[i].on && pellets[i].kind == kind) return i;
  return -1;
}

// ============================================================
// 蝴蝶鲤行为
// ============================================================
// 锁定一颗浮粮：喂食期间不换目标（换目标会让接近方向反转 → 原地左右翻转抽搐）
int pickKoiPellet() {
  if (kLock >= 0 && pellets[kLock].on && pellets[kLock].kind == SP_KOI) return kLock;
  int best = -1;
  float bs = 1e9f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind != SP_KOI) continue;
    float s = fabsf(p.x - kx) + 0.35f * fabsf(p.y - ky);
    int d = (p.x >= kx) ? 1 : -1;
    if (d != kdir) s += 26.0f;          // 优先同侧，少掉头
    if (s < bs) { bs = s; best = i; }
  }
  kLock = best;
  if (best >= 0) kAppDir = (pellets[best].x >= kx) ? 1 : -1;
  return best;
}

// 退出喂食/兴奋后，沿当前朝向挑一个前方漫游点（避免在原地镜像翻转）
void koiWanderAhead(uint32_t ms) {
  int tx = (int)(kx + kdir * random(26, 72));
  int ty = random((int)KOI_MINY, (int)KOI_MAXY);
  ktx = constrain(tx, (int)KOI_MINX, (int)KOI_MAXX);
  kty = constrain(ty, (int)KOI_MINY, (int)KOI_MAXY);
  kNextWander = ms + random(3200, 6800);
}

void updateKoi(uint32_t ms, float dt) {
  bool excited = (kExciteStart != 0 && (ms - kExciteStart) < TEASE_MS);
  if (kExciteStart != 0 && !excited) {
    kExciteStart = 0;
    kExRho = 1.0f;
    koiWanderAhead(ms);
  }

  int pi = pickKoiPellet();
  bool feeding = (pi >= 0);
  if (kFeedPrev && !feeding) koiWanderAhead(ms);
  kFeedPrev = feeding;

  const float kSc = KOI_SCALE;
  const float mu = KOI_MOUTH_U * kSc, mv = KOI_MOUTH_V * kSc;
  float moved = 0;
  float tp = kpitch;
  float pitchClamp = 0.60f, pitchRate = 0.10f;

  if (feeding) {
    // 进食优先：锁定的颗粒 + 固定接近方向；站位在颗粒一侧，身体斜仰 20° 让嘴贴到颗粒
    Pellet& p = pellets[pi];
    kdir = kAppDir;
    kExciteStart = 0;            // 喂食打断兴奋绕游（否则吃完会瞬移回旧轨道点）
    const float feedPitch = 0.34f;
    float caT = cosf(feedPitch), saT = sinf(feedPitch);
    float ca = cosf(kpitch), sa = sinf(kpitch);
    float mouthX = kx + kdir * (mu * ca + mv * sa);
    float mouthY = ky + (-mu * sa + mv * ca);
    // 站位点：身体斜仰 20°，嘴正好落在颗粒上
    float tx = p.x - kdir * (mu * caT + mv * saT);
    float ty = p.y + 1.0f + mu * saT - mv * caT;
    if (ty < 16.0f) ty = 16.0f;
    float dxT = tx - kx, dyT = ty - ky;
    float dT = sqrtf(dxT * dxT + dyT * dyT);
    // 只有真正到站位后（且嘴对着颗粒）才张嘴吞；半路头扫过颗粒不触发，避免「定住-松开」抖动
    bool atPellet = (dT < 3.0f) && (fabsf(mouthX - p.x) < 6.4f * kSc && fabsf(mouthY - p.y) < 7.0f * kSc);
    if (atPellet) {
      if (kGulpStart == 0) kGulpStart = ms;
      uint32_t el = ms - kGulpStart;
      if (el > 110 && el < 250) {
        eatPellet(pi, ms);
        kGulpStart = 0;
        kEating = false;
      } else {
        kEating = true;
      }
      tp = feedPitch + 0.05f * gapeFrom(kGulpStart, ms);
      pitchRate = 0.16f;
    } else {
      kGulpStart = 0;
      kEating = false;
      // 到目标的距离越近越慢，平滑滑到站位后停稳，不硬刹
      float speed = KOI_DART * 0.95f;
      if (dT < 30.0f) speed *= (0.22f + 0.78f * dT / 30.0f);
      float pathPitch = atan2f(-dyT, fabsf(dxT) + 6.0f);
      float near = clampf(1.0f - dT / 22.0f);        // 接近站位时抬头角收敛到进食角
      tp = mixf(constrain(pathPitch, -0.62f, 0.74f), feedPitch, near);
      pitchRate = 0.12f;
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        kx += dxT / dT * step;
        ky += dyT / dT * step;
        moved = step;
      }
    }
  } else if (excited) {
    // 兴奋：沿椭圆轨道匀速绕游。位置直接由轨道参数给出，速度方向即轨道切向，
    // 掉头只发生在轨道左右两端（此时鱼身近乎竖直，镜像翻转不可见）
    kGulpStart = 0;
    kEating = false;
    kLock = -1;
    kExRho += (1.0f - kExRho) * min(1.0f, dt * 2.6f);
    float s0 = sinf(kExTheta), c0 = cosf(kExTheta);
    float tanLen = sqrtf(KOI_EX_RX * KOI_EX_RX * s0 * s0 + KOI_EX_RY * KOI_EX_RY * c0 * c0);
    float dTh = (KOI_DART * 1.35f) / (tanLen * (kExRho > 0.55f ? kExRho : 0.55f)) * dt;
    float oldX = kx, oldY = ky;
    kExTheta += dTh;
    if (kExTheta > 6.2831853f) kExTheta -= 6.2831853f;
    kx = KOI_EX_CX + KOI_EX_RX * kExRho * cosf(kExTheta);
    ky = KOI_EX_CY + KOI_EX_RY * kExRho * sinf(kExTheta);
    float vx = kx - oldX, vy = ky - oldY;
    moved = sqrtf(vx * vx + vy * vy);
    if (fabsf(vx) > 0.02f) kdir = (vx > 0) ? 1 : -1;
    tp = atan2f(-vy, fabsf(vx) + 1.5f);
    pitchClamp = 1.05f;
    pitchRate = 0.16f;
    if (random(0, 36) == 0)
      spawnParticle(kx + kdir * mu * 0.9f, ky + mv - 2.0f, 0.0f, -0.3f, -0.006f, 26, 220, 244, 252, true, (uint8_t)1);
  } else {
    kGulpStart = 0;
    kEating = false;
    if (ms > kNextWander || (fabsf(kx - ktx) < 4 && fabsf(ky - kty) < 4)) {
      ktx = random((int)KOI_MINX, (int)KOI_MAXX);
      kty = random((int)KOI_MINY, (int)KOI_MAXY);
      kNextWander = ms + random(3600, 7200);
    }
    float dx = ktx - kx, dy = kty - ky;
    float dT = sqrtf(dx * dx + dy * dy);
    float speed = KOI_CRUISE * (st.hunger < 25 ? 0.65f : 1.0f);
    if (dT > 0.8f) {
      float step = speed * dt;
      if (step > dT) step = dT;
      kx += dx / dT * step;
      ky += dy / dT * step;
      moved = step;
      if (fabsf(dx) > 8.0f) kdir = dx > 0 ? 1 : -1;      // 目标明显在身后才掉头
      if (dT > 6.0f) tp = atan2f(-dy, fabsf(dx) + 8.0f);
    }
  }

  tp = constrain(tp, -pitchClamp, pitchClamp);
  kpitch += (tp - kpitch) * pitchRate;

  // 屏幕安全边界（固定值，不随模式跳变：旧版进食/平时边界不同，吃完最后一颗会瞬移一截）
  if (kx < 28.0f) kx = 28.0f;
  if (kx > 212.0f) kx = 212.0f;
  if (ky > 198.0f) ky = 198.0f;
  if (ky < 13.0f) ky = 13.0f;

  kSpeed = moved / (dt > 0 ? dt : 0.04f);
  // 摆尾相位：频率随速度平滑变化，每帧最多前进 1 个精灵帧
  kClock += dt * 6.2831853f * (0.46f + 0.46f * min(kSpeed / 30.0f, 1.0f)) * ((excited && !feeding) ? 1.60f : 1.0f);
  if (kClock > 6283.0f) kClock -= 6283.0f;
}

// ============================================================
// 泰国斗鱼行为
// ============================================================
int pickBettaPellet() {
  if (bLock >= 0 && pellets[bLock].on && pellets[bLock].kind == SP_BETTA) return bLock;
  int best = -1;
  float bs = 1e9f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind != SP_BETTA) continue;
    float s = fabsf(p.x - bx) + 0.35f * fabsf(p.y - by);
    int d = (p.x >= bx) ? 1 : -1;
    if (d != bdir) s += 22.0f;
    if (s < bs) { bs = s; best = i; }
  }
  bLock = best;
  if (best >= 0) bAppDir = (pellets[best].x >= bx) ? 1 : -1;
  return best;
}

void bettaWanderAhead(uint32_t ms) {
  int tx = (int)(bx + bdir * random(20, 56));
  int ty = random((int)BETTA_MINY, (int)BETTA_MAXY);
  btx = constrain(tx, (int)BETTA_MINX, (int)BETTA_MAXX);
  bty = constrain(ty, (int)BETTA_MINY, (int)BETTA_MAXY);
  bNextWander = ms + random(3200, 6400);
}

void updateBetta(uint32_t ms, float dt) {
  // 展鳍：吃完 / 逗它 / 偶尔自发示威
  static uint32_t nextRandomFlare = 6000;
  if (ms > nextRandomFlare && bFlareUntil < ms && !bAirMode) {
    bFlareUntil = ms + 1500;
    nextRandomFlare = ms + random(12000, 22000);
  }
  bool wantFlare = (bFlareUntil > ms);
  bFlare += ((wantFlare ? 1.0f : 0.0f) - bFlare) * 0.12f;

  if (bNextAir == 0) bNextAir = ms + random(7000, 13000);

  int pi = pickBettaPellet();
  bool feeding = (pi >= 0);
  if (bFeedPrev && !feeding) {
    bFlareUntil = ms + 1900;        // 吃完收尾：满意地展鳍悬停
    bettaWanderAhead(ms);
  }
  bFeedPrev = feeding;

  const float bSc = BETTA_SCALE;
  const float mu = BETTA_MOUTH_U * bSc, mv = BETTA_MOUTH_V * bSc;
  float moved = 0;
  float tp = 0.02f;
  float pitchRate = 0.12f;
  bEating = false;

  if (feeding) {
    // 进食优先：锁定颗粒 + 固定接近方向；站位在颗粒一侧、抬头 20° 让嘴贴到颗粒
    Pellet& p = pellets[pi];
    bdir = bAppDir;
    bAirMode = false;
    bFlareUntil = 0;                // 进食时不摆展鳍
    const float feedPitch = 0.34f;
    float caT = cosf(feedPitch), saT = sinf(feedPitch);
    float ca = cosf(bpitch), sa = sinf(bpitch);
    float mouthX = bx + bdir * (mu * ca + mv * sa);
    float mouthY = by + (-mu * sa + mv * ca);
    float tx = p.x - bdir * (mu * caT + mv * saT);
    float ty = p.y + 1.0f + mu * saT - mv * caT;
    if (ty < 22.0f) ty = 22.0f;
    float dxT = tx - bx, dyT = ty - by;
    float dT = sqrtf(dxT * dxT + dyT * dyT);
    // 到站位且嘴对着颗粒才张嘴（半路扫过不触发，避免「定住-松开」）
    bool atPellet = (dT < 3.0f) && (fabsf(mouthX - p.x) < 4.8f && fabsf(mouthY - p.y) < 5.6f);
    if (atPellet) {
      if (bGulpStart == 0) bGulpStart = ms;
      uint32_t el = ms - bGulpStart;
      if (el > 100 && el < 240) {
        eatPellet(pi, ms);
        bGulpStart = 0;
      } else {
        bEating = true;
      }
      tp = feedPitch + 0.05f * gapeFrom(bGulpStart, ms);
      pitchRate = 0.16f;
    } else {
      bGulpStart = 0;
      float speed = BETTA_DART * 1.15f;
      if (dT < 24.0f) speed *= (0.20f + 0.80f * dT / 24.0f);
      float pathPitch = atan2f(-dyT, fabsf(dxT) + 6.0f);
      float near = clampf(1.0f - dT / 18.0f);
      tp = mixf(constrain(pathPitch, -0.50f, 0.68f), feedPitch, near);
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        bx += dxT / dT * step;
        by += dyT / dT * step;
        moved = step;
      }
    }
  } else if (bAirMode) {
    // 上浮换气（迷鳃鱼习性）
    bGulpStart = 0;
    if (by < 36.0f) {
      if (bAirGulpStart == 0) bAirGulpStart = ms;
      uint32_t el = ms - bAirGulpStart;
      if (el > 120 && el < 420) {
        bGulpStart = bAirGulpStart;
        if (el > 240 && el < 264) {
          // 换完气吐一串小气泡
          for (int k = 0; k < 3; k++)
            spawnParticle(bx + bdir * mu + random(-3, 4), 20 + k * 2, 0, random(-12, -6) / 10.0f, -0.003f, 28 + k * 6, 220, 244, 252, true, (uint8_t)(1 + (k % 2)));
        }
      }
      if (el > 520) { bAirMode = false; bGulpStart = 0; bNextAir = ms + random(9000, 17000); }
      tp = 0.12f;
    } else {
      float dy = 34.0f - by;
      float step = 22.0f * dt;
      if (step > dy) step = dy;
      by += step;
      moved = step;
      bx += (120.0f - bx) * min(1.0f, dt * 0.9f);
      bdir = (bx > 120.0f) ? -1 : 1;
      tp = 0.36f;
    }
  } else {
    if (ms > bNextAir) {
      bAirMode = true;
      bAirGulpStart = 0;
      bFlareUntil = 0;           // 不再摆展鳍
    } else {
      if (wantFlare) {
        // 展鳍示威：原地悬停，鳍在慢摆（draw 里叠一点游移），不再追漫游点
        btx = bx; bty = by;
        if (fabsf(bx - 120.0f) > 14.0f) bdir = (bx > 120.0f) ? -1 : 1;
      } else if (ms > bNextWander || (fabsf(bx - btx) < 3 && fabsf(by - bty) < 3)) {
        btx = random((int)BETTA_MINX, (int)BETTA_MAXX);
        bty = random((int)BETTA_MINY, (int)BETTA_MAXY);
        bNextWander = ms + random(2600, 5200);
      }
      float dx = btx - bx, dy = bty - by;
      float dT = sqrtf(dx * dx + dy * dy);
      float speed = BETTA_CRUISE * (st.hunger < 25 ? 0.7f : 1.0f);
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        bx += dx / dT * step;
        by += dy / dT * step;
        moved = step;
        if (fabsf(dx) > 6.0f) bdir = dx > 0 ? 1 : -1;
        if (dT > 5.0f) tp = atan2f(-dy, fabsf(dx) + 6.0f);
      }
    }
  }

  tp = constrain(tp, -0.46f, 0.60f);
  bpitch += (tp - bpitch) * pitchRate;

  // 屏幕安全边界（固定值，不随模式跳变，避免吃完最后一颗时瞬移）
  if (bx < 24.0f) bx = 24.0f;
  if (bx > 216.0f) bx = 216.0f;
  if (by < 24.0f) by = 24.0f;
  if (by > 198.0f) by = 198.0f;

  bSpeed = moved / (dt > 0 ? dt : 0.04f);
  bClock += dt * 6.2831853f * (0.40f + 0.30f * min(bSpeed / 24.0f, 1.0f) + 0.72f * bFlare);
  if (bClock > 6283.0f) bClock -= 6283.0f;
}

// ============================================================
// 黄金虾虎行为
// ============================================================
inline float gobyBaseY(float x) { return GOBY_PERCH_Y; }

void updateGoby(uint32_t ms, float dt) {
  float speed = 0;

  // 眨眼
  if (gNextBlink == 0) gNextBlink = ms + random(2200, 4200);
  if (ms > gNextBlink) { gBlinkStart = ms; gNextBlink = ms + random(2400, 5200); }
  if (gBlinkStart != 0 && ms - gBlinkStart > 170) gBlinkStart = 0;

  // 1) 有沉底虾粮 → 快速赶去吃
  int pi = -1;
  float bestD = 1e9f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind != SP_GOBY) continue;
    float d = fabsf(p.x - gx);
    if (d < bestD) { bestD = d; pi = i; }
  }
  if (pi >= 0 && gState != 4 && gState != 5) {
    Pellet& p = pellets[pi];
    // 若颗粒还在下沉且离得远：抬头盯着它等待
    if (!p.landed && p.y < 150) {
      gState = 0;
      if (fabsf(p.x - gx) > 6.0f) gdir = (p.x >= gx) ? 1 : -1;   // 大死区：颗粒左右漂 ±2.4px 不跟着来回翻
      gpitch += (0.24f - gpitch) * 0.10f;
      gy += (GOBY_PERCH_Y - gy) * 0.25f;
    } else {
      if (gState != 3) { gStateStart = ms; gHopPh = 0; }
      gState = 3;
      float dx = p.x - gx;
      float adx = fabsf(dx);
      if (fabsf(dx) > 3.5f) gdir = (dx > 0) ? 1 : -1;     // 带死区，避免在颗粒正下方来回翻转
      if (p.landed && adx < 11.0f) {
        gState = 4;
        gGulpStart = ms;
        gy = GOBY_PERCH_Y;
      } else if (adx > 0.5f) {
        // 快速蹦跳式前进：3Hz 小跳，相位逐帧累加（旧版按 millis 算 4Hz|sin| 在 25fps 下混叠成乱跳）
        float stp = 132.0f * dt;
        if (stp > adx) stp = adx;
        gx += (dx > 0 ? 1 : -1) * stp;
        speed = stp / dt;
        gHopPh += dt * 6.2831853f * 3.0f;
        if (gHopPh > 6283.1853f) gHopPh -= 6283.1853f;
        gy = GOBY_PERCH_Y - 3.5f * fabsf(sinf(gHopPh));
        gpitch += (((p.landed ? -0.08f : 0.16f)) - gpitch) * 0.12f;
      } else {
        // 已到落点正下方：收脚等颗粒落地
        gy += (GOBY_PERCH_Y - gy) * 0.25f;
        gpitch += (((p.landed ? -0.08f : 0.22f)) - gpitch) * 0.12f;
      }
    }
  } else if (gState == 4) {
    // 吞咽：低头一口
    gy += (GOBY_PERCH_Y - gy) * 0.3f;
    gpitch += ((-0.10f) - gpitch) * 0.18f;
    uint32_t el = ms - gGulpStart;
    if (el > 70 && el < 230 && pi >= 0) {
      eatPellet(pi, ms);
      gState = 5;
      gHappyStart = ms;
    }
    if (el > GULP_MS) { gState = 0; gGulpStart = 0; }
  } else if (gState == 5) {
    // 吃完满足地原地轻跳摆尾
    uint32_t el = ms - gHappyStart;
    float p = el / 900.0f;
    gy = GOBY_PERCH_Y - 4.0f * fabsf(sinf(p * 6.2831853f));
    gpitch += (0.08f - gpitch) * 0.15f;
    gClock += dt * 6.2831853f * 0.25f;
    if (el > 900) { gState = 0; gNextHop = ms + random(1500, 3000); }
  } else if (gState == 1) {
    // 蹦跳换位置：抛物线 + 俯仰平滑翻转（旧版在最高点俯仰突变）
    uint32_t el = ms - gStateStart;
    float p = clampf(el / (float)gStateDur);
    gx = gFromX + (gToX - gFromX) * p;
    gy = GOBY_PERCH_Y - 9.0f * sinf(p * 3.1415926f);
    gpitch = 0.08f + 0.20f * sinf(p * 6.2831853f);
    speed = fabsf(gToX - gFromX) / (gStateDur / 1000.0f);
    if (el >= gStateDur) {
      gx = gToX;
      gState = 0;
      gy = GOBY_PERCH_Y;
      gpitch = 0.08f;
      gNextHop = ms + random(2600, 5200);
      for (int k = 0; k < 4; k++)
        spawnParticle(gx + random(-5, 6), gy + 10, random(-10, 11) / 10.0f, random(-10, -2) / 10.0f, 0.03f,
                      random(10, 20), 228, 208, 160, false, (uint8_t)1);
    }
  } else if (gState == 2) {
    // 低头拱沙：嘴一张一合，吐出细沙
    uint32_t el = ms - gStateStart;
    float p = el / (float)gStateDur;
    gpitch += ((-0.34f) - gpitch) * 0.14f;
    gy = GOBY_PERCH_Y + 3.0f * sinf(p * 3.1415926f);
    if (el < gStateDur * 0.55f) {
      gSifting = true;
      gGulpStart = gStateStart + 60;      // 张嘴
      if (random(0, 6) == 0)
        spawnParticle(gx + gdir * (GOBY_MOUTH_U * GOBY_SCALE), gy + 6, gdir * (random(4, 12) / 10.0f), random(-6, 2) / 10.0f, 0.035f,
                      random(10, 22), 228, 208, 160, false, (uint8_t)1);
    } else {
      gSifting = false;
      gGulpStart = 0;
    }
    if (el >= gStateDur) {
      gState = 0;
      gSifting = false;
      gGulpStart = 0;
      gNextSift = ms + random(4800, 9800);
    }
  } else {
    // 歇息：胸鳍支在沙上，偶尔眨眼、摆尾
    if (gGulpStart != 0 && !gulpActive(gGulpStart, ms)) gGulpStart = 0;
    gSifting = false;
    gy += (GOBY_PERCH_Y - gy) * 0.2f;
    gpitch += (0.08f - gpitch) * 0.10f;
    if (gNextHop == 0) gNextHop = ms + random(2400, 4800);
    if (gNextSift == 0) gNextSift = ms + random(4200, 7600);
    if (ms > gNextSift && pi < 0) {
      gState = 2; gStateStart = ms; gStateDur = GOBY_SIFT_MS;
    } else if (ms > gNextHop && pi < 0) {
      gState = 1; gStateStart = ms; gStateDur = GOBY_HOP_MS;
      gFromX = gx;
      float nx = gx + (random(0, 2) ? 1 : -1) * random(22, 44);
      if (nx < GOBY_MINX) nx = GOBY_MINX + random(4, 24);
      if (nx > GOBY_MAXX) nx = GOBY_MAXX - random(4, 24);
      gToX = nx;
      gdir = nx >= gx ? 1 : -1;
      gHopSeed++;
    }
  }

  if (gx < GOBY_MINX) gx = GOBY_MINX;
  if (gx > GOBY_MAXX) gx = GOBY_MAXX;
  gClock += dt * 6.2831853f * (0.55f + 0.40f * min(speed / 60.0f, 1.0f));
  if (gClock > 6283.0f) gClock -= 6283.0f;
}


// ============================================================
// 夜光水母行为
// ============================================================
int pickJellyPellet() {
  if (jLock >= 0 && pellets[jLock].on && pellets[jLock].kind == SP_JELLY) return jLock;
  int best = -1;
  float bs = 1e9f;
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind != SP_JELLY) continue;
    float s = fabsf(p.x - jx) + 0.55f * fabsf(p.y - jy);
    if (s < bs) { bs = s; best = i; }
  }
  jLock = best;
  return best;
}

void jellyWander(uint32_t ms) {
  jWanderX = random(38, 203);
  jWanderY = random(44, 171);
  jNextWander = ms + random(4600, 8600);
}

void updateJelly(uint32_t ms, float dt) {
  bool excited = (jExciteStart != 0 && (ms - jExciteStart) < TEASE_MS);
  if (jExciteStart != 0 && !excited) { jExciteStart = 0; jellyWander(ms); }
  if (jNextWander == 0 || ms > jNextWander) jellyWander(ms);

  int pi = pickJellyPellet();
  bool feeding = (pi >= 0);
  if (jFeedPrev && !feeding) { jellyWander(ms); jLock = -1; }
  jFeedPrev = feeding;

  float hz = feeding ? JELLY_HZ_FEED : (excited ? JELLY_HZ_EX : JELLY_HZ);
  jClock += dt * 6.2831853f * hz;
  if (jClock > 6283.0f) jClock -= 6283.0f;
  float s = sinf(jClock);
  float bellY = jy + (JELLY_MOUTH_V * JELLY_SCALE) * cosf(jpitch);

  float dvx = 0, dvy = 0;
  float glowTarget = 0.0f;
  bool kin = false;          // true = 进食/兴奋（一阶速度跟随），false = 自由漂浮（喷水推进）

  if (feeding) {
    kin = true;
    Pellet& p = pellets[pi];
    float typ = p.y - (JELLY_MOUTH_V * JELLY_SCALE);   // 让伞盖中心对准浮游生物
    float dx = p.x - jx, dy = typ - jy;
    float d = sqrtf(dx * dx + dy * dy);
    bool atFood = (d < 7.0f) && (fabsf(jx - p.x) < 8.0f) && (fabsf(bellY - p.y) < 9.0f);
    if (atFood) {
      if (jGulpStart == 0) jGulpStart = ms;
      uint32_t el = ms - jGulpStart;
      if (el > 90 && el < 240) { eatPellet(pi, ms); jGulpStart = 0; jLock = -1; }
      glowTarget = 0.55f;
    } else {
      jGulpStart = 0;
      float sp = 40.0f;
      if (d < 26.0f) sp *= (0.25f + 0.75f * d / 26.0f);
      if (d > 0.1f) { dvx = dx / d * sp; dvy = dy / d * sp; }
      glowTarget = 0.28f;
    }
  } else if (excited) {
    // 受惊/兴奋：原地加快脉动并强烈发光，小幅上浮飘动
    kin = true;
    jGulpStart = 0;
    dvx = constrain((jWanderX - jx) * 0.35f, -9.0f, 9.0f);
    dvy = constrain((jWanderY - 16.0f - jy) * 0.35f, -12.0f, 12.0f);
    glowTarget = 1.35f;
  } else {
    jGulpStart = 0;
    // 自由漂浮：收缩半周向上喷水推进，平时缓沉 + 弹簧回到漫游点
    float thrust = 52.0f * (hz / JELLY_HZ) * (s > 0 ? s : 0.0f);
    jvy += (-thrust + 14.0f + (jWanderY - jy) * 0.55f) * dt;
    jvy *= (1.0f - 0.85f * dt);
    jvx += ((jWanderX - jx) * 0.50f - jvx * 1.0f) * dt;
    jx += jvx * dt;
    jy += jvy * dt;
    if (jx < JELLY_MINX) { jx = JELLY_MINX; jvx = fabsf(jvx) * 0.5f; }
    if (jx > JELLY_MAXX) { jx = JELLY_MAXX; jvx = -fabsf(jvx) * 0.5f; }
    if (jy < JELLY_MINY) { jy = JELLY_MINY; jvy = fabsf(jvy) * 0.4f; }
    if (jy > JELLY_MAXY) { jy = JELLY_MAXY; jvy = -fabsf(jvy) * 0.4f; }
    glowTarget = 0.0f;
  }

  if (kin) {
    // 一阶速度跟随目标速度：平滑加减速、不超调
    float k = min(1.0f, dt * 2.4f);
    jvx += (dvx - jvx) * k;
    jvy += (dvy - jvy) * k;
    jx += jvx * dt;
    jy += jvy * dt;
    if (jx < 20.0f) { jx = 20.0f; jvx = 0; }
    if (jx > 220.0f) { jx = 220.0f; jvx = 0; }
    if (jy < 28.0f) { jy = 28.0f; jvy = 0; }
    if (jy > 190.0f) { jy = 190.0f; jvy = 0; }
    if (excited && random(0, 24) == 0)
      spawnParticle(jx + random(-14, 15), jy + random(-12, 8), random(-4, 5) / 10.0f, random(-5, 2) / 10.0f, 0,
                    random(14, 24), 170, 240, 255, false, (uint8_t)1);
  }

  float tp = constrain(-jvx * 0.030f, -0.24f, 0.24f);
  jpitch += (tp - jpitch) * min(1.0f, dt * 2.2f);
  jGlow += (glowTarget - jGlow) * min(1.0f, dt * 3.0f);
}

// ============================================================
// 小丑鱼行为（一对，守着海葵，吃浮水薄片）
// ============================================================
int pickClownPellet(int i) {
  PetFish& f = cf[i];
  if (f.lock >= 0 && pellets[f.lock].on && pellets[f.lock].kind == SP_REEF) return f.lock;
  int other = cf[1 - i].lock;
  bool otherValid = (other >= 0 && pellets[other].on && pellets[other].kind == SP_REEF);
  int best = -1;
  float bs = 1e9f;
  for (int k = 0; k < MAX_PELLETS; k++) {
    Pellet& p = pellets[k];
    if (!p.on || p.kind != SP_REEF) continue;
    if (otherValid && k == other) continue;        // 另一条已认领，不抢
    float s = fabsf(p.x - f.x) + 0.35f * fabsf(p.y - f.y);
    int d = (p.x >= f.x) ? 1 : -1;
    if (d != f.dir) s += 20.0f;
    if (s < bs) { bs = s; best = k; }
  }
  f.lock = best;
  if (best >= 0) f.appDir = (pellets[best].x >= f.x) ? 1 : -1;
  return best;
}

void clownWanderAhead(int i, uint32_t ms) {
  PetFish& f = cf[i];
  float tx, ty;
  if (i == 0) {
    // 领头鱼在全缸范围内挑选巡游点（偶尔仍回海葵上方）
    if (random(0, 100) < 30) {
      tx = CLOWN_HOME_X + random(-40, 41);
      ty = CLOWN_HOME_Y + random(-50, 21);
    } else {
      tx = random((int)CLOWN_MINX + 16, (int)CLOWN_MAXX - 15);
      ty = random((int)CLOWN_MINY + 18, (int)CLOWN_MAXY - 18);
    }
  } else {
    const PetFish& L = cf[0];      // 跟班：贴在同伴身后偏下一点
    tx = L.x - L.dir * random(22, 38);
    ty = L.y + random(-2, 16);
  }
  f.tx = constrain(tx, CLOWN_MINX + 10.0f, CLOWN_MAXX - 10.0f);
  f.ty = constrain(ty, CLOWN_MINY + 14.0f, CLOWN_MAXY - 8.0f);
  f.nextWander = ms + random(2800, 5600);
}

void updateClown(uint32_t ms, float dt) {
  bool excited = (cExciteStart != 0 && (ms - cExciteStart) < TEASE_MS);
  if (cExciteStart != 0 && !excited) {
    cExciteStart = 0;
    cf[0].nextWander = 0;
    cf[1].nextWander = 0;
  }
  const float sc = CLOWN_SCALE;
  const float mu = CLOWN_MOUTH_U * sc, mv = CLOWN_MOUTH_V * sc;

  for (int i = 0; i < 2; i++) {
    PetFish& f = cf[i];
    int pi = pickClownPellet(i);
    bool feeding = (pi >= 0);
    if (f.feedPrev && !feeding) clownWanderAhead(i, ms);
    f.feedPrev = feeding;

    float moved = 0;
    float tp = f.pitch;
    float pitchRate = 0.12f;

    if (feeding) {
      // 与蝴蝶鲤同一套稳妥模型：锁定颗粒 + 固定接近方向 + 到站位才张嘴
      Pellet& p = pellets[pi];
      f.dir = f.appDir;
      if (i == 0) cExciteStart = 0;
      const float feedPitch = 0.34f;
      float caT = cosf(feedPitch), saT = sinf(feedPitch);
      float ca = cosf(f.pitch), sa = sinf(f.pitch);
      float mouthX = f.x + f.dir * (mu * ca + mv * sa);
      float mouthY = f.y + (-mu * sa + mv * ca);
      float tx = p.x - f.dir * (mu * caT + mv * saT);
      float ty = p.y + 1.0f + mu * saT - mv * caT;
      if (ty < 22.0f) ty = 22.0f;
      float dxT = tx - f.x, dyT = ty - f.y;
      float dT = sqrtf(dxT * dxT + dyT * dyT);
      bool atPellet = (dT < 3.0f) && (fabsf(mouthX - p.x) < 5.0f && fabsf(mouthY - p.y) < 5.8f);
      if (atPellet) {
        if (f.gulpStart == 0) f.gulpStart = ms;
        uint32_t el = ms - f.gulpStart;
        if (el > 100 && el < 240) { eatPellet(pi, ms); f.gulpStart = 0; f.lock = -1; }
        tp = feedPitch + 0.05f * gapeFrom(f.gulpStart, ms);
        pitchRate = 0.16f;
      } else {
        f.gulpStart = 0;
        float speed = CLOWN_DART * 1.10f;
        if (dT < 26.0f) speed *= (0.20f + 0.80f * dT / 26.0f);
        float pathPitch = atan2f(-dyT, fabsf(dxT) + 6.0f);
        float near = clampf(1.0f - dT / 20.0f);
        tp = mixf(constrain(pathPitch, -0.52f, 0.70f), feedPitch, near);
        if (dT > 0.8f) {
          float step = speed * dt;
          if (step > dT) step = dT;
          f.x += dxT / dT * step;
          f.y += dyT / dT * step;
          moved = step;
        }
      }
    } else if (excited) {
      // 躲进海葵：两条鱼各自贴着海葵两侧触手悬停、急摆尾
      f.gulpStart = 0;
      f.lock = -1;
      float tx = CLOWN_ANEMONE_X + (i == 0 ? -18.0f : 18.0f) + sinf(ms * 0.0040f + i * 2.0f) * 3.0f;
      float ty = CLOWN_ANEMONE_Y - 24.0f + sinf(ms * 0.0050f + i) * 2.0f;
      float dx = tx - f.x, dy = ty - f.y;
      float dT = sqrtf(dx * dx + dy * dy);
      float speed = CLOWN_DART * 1.45f;
      if (dT < 18.0f) speed *= (0.25f + 0.75f * dT / 18.0f);
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        f.x += dx / dT * step;
        f.y += dy / dT * step;
        moved = step;
        if (fabsf(dx) > 2.0f && dT > 6.0f) f.dir = (dx > 0) ? 1 : -1;
      }
      tp = constrain(atan2f(-dy, fabsf(dx) + 12.0f), -0.40f, 0.50f);
    } else {
      f.gulpStart = 0;
      if (f.nextWander == 0 || ms > f.nextWander || (fabsf(f.x - f.tx) < 3.0f && fabsf(f.y - f.ty) < 3.0f))
        clownWanderAhead(i, ms);
      float dx = f.tx - f.x, dy = f.ty - f.y;
      float dT = sqrtf(dx * dx + dy * dy);
      float speed = CLOWN_CRUISE * (st.hunger < 25 ? 0.7f : 1.0f);
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        f.x += dx / dT * step;
        f.y += dy / dT * step;
        moved = step;
        if (fabsf(dx) > 6.0f) f.dir = (dx > 0) ? 1 : -1;
        if (dT > 5.0f) tp = atan2f(-dy, fabsf(dx) + 7.0f);
      }
    }

    tp = constrain(tp, -0.48f, 0.62f);
    f.pitch += (tp - f.pitch) * pitchRate;

    if (f.x < CLOWN_MINX) f.x = CLOWN_MINX;
    if (f.x > CLOWN_MAXX) f.x = CLOWN_MAXX;
    if (f.y < CLOWN_MINY) f.y = CLOWN_MINY;
    if (f.y > CLOWN_MAXY) f.y = CLOWN_MAXY;

    f.speed = moved / (dt > 0 ? dt : 0.04f);
    f.clock += dt * 6.2831853f * (0.42f + 0.34f * min(f.speed / 22.0f, 1.0f) + (excited ? 0.85f : 0.0f));
    if (f.clock > 6283.0f) f.clock -= 6283.0f;
  }
  // 海葵触手摆动：受惊时加快；软珊瑚同受逗弄影响
  anClock += dt * (excited ? 2.6f : 1.45f);
  if (anClock > 6283.0f) anClock -= 6283.0f;
  coClock += dt * (excited ? 2.4f : 1.15f);
  if (coClock > 6283.0f) coClock -= 6283.0f;
}

// ============================================================
// 光鳃鱼群（珊瑚礁造景的一部分）：绕珊瑚丛上方结群环游，逗弄时加速收拢绕礁快游
// ============================================================
static const float REEF_RHO0[REEF_FISH_N] = { 1.08f, 0.84f, 0.98f };

void resetReefSchool() {
  for (int i = 0; i < REEF_FISH_N; i++) {
    float th = -0.9f + i * 2.1f;
    float rho = REEF_RHO0[i];
    float x = REEF_CX + REEF_EX_RX * rho * cosf(th);
    float y = REEF_CY + REEF_EX_RY * rho * sinf(th);
    rf[i] = {x, y, 0.02f, x, y, i * 1.7f, 0, (sinf(th) > 0) ? 1 : -1, -1, 1, 0, 0, false, th, rho};
  }
}

void updateChromi(uint32_t ms, float dt) {
  bool excited = (rExciteStart != 0 && (ms - rExciteStart) < TEASE_MS);
  if (rExciteStart != 0 && !excited) rExciteStart = 0;
  float speed = excited ? REEF_DART * 0.95f : REEF_CRUISE * (st.hunger < 25 ? 0.75f : 1.0f);

  for (int i = 0; i < REEF_FISH_N; i++) {
    PetFish& f = rf[i];
    // 轨道半径：平时各自偏内/偏外错开成松散鱼群，逗弄时收拢到同一条轨道
    float target = excited ? 0.78f : REEF_RHO0[i];
    f.exRho += (target - f.exRho) * min(1.0f, dt * (excited ? 2.6f : 0.9f));
    float s0 = sinf(f.exTheta), c0 = cosf(f.exTheta);
    float tanLen = sqrtf(REEF_EX_RX * REEF_EX_RX * s0 * s0 + REEF_EX_RY * REEF_EX_RY * c0 * c0);
    float dTh = speed / (tanLen * (f.exRho > 0.55f ? f.exRho : 0.55f)) * dt;
    float ox = f.x, oy = f.y;
    f.exTheta += dTh;
    if (f.exTheta > 6.2831853f) f.exTheta -= 6.2831853f;
    f.x = REEF_CX + REEF_EX_RX * f.exRho * cosf(f.exTheta);
    f.y = REEF_CY + REEF_EX_RY * f.exRho * sinf(f.exTheta);
    float vx = f.x - ox, vy = f.y - oy;
    f.speed = sqrtf(vx * vx + vy * vy) / (dt > 0 ? dt : 0.04f);
    if (fabsf(vx) > 0.02f) f.dir = (vx > 0) ? 1 : -1;
    const float pcl = excited ? 1.05f : 0.62f;
    float tp = constrain(atan2f(-vy, fabsf(vx) + 1.2f), -pcl, pcl);
    f.pitch += (tp - f.pitch) * 0.14f;
    f.clock += dt * 6.2831853f * (0.46f + 0.42f * min(f.speed / 26.0f, 1.0f) + (excited ? 0.85f : 0.0f));
    if (f.clock > 6283.0f) f.clock -= 6283.0f;
  }
}

// ============================================================
// 叶羊海蛞蝓：平时贴沙面缓慢爬行、偶尔离底游到全缸；
// 撒绿藻片沉底后爬过去刮食，逗它一下会受惊离底快速游遍整缸
// ============================================================
int pickNudiPellet() {
  if (nLock >= 0 && pellets[nLock].on && pellets[nLock].landed && pellets[nLock].kind == SP_NUDI) return nLock;
  int best = nearestPellet(nx, SP_NUDI, true);
  nLock = best;
  if (best >= 0) nAppDir = (pellets[best].x >= nx) ? 1 : -1;
  return best;
}

void nudiWanderAhead(uint32_t ms) {
  int tx, ty;
  if (random(0, 100) < 72) {
    tx = (int)(nx + ndir * random(24, 64));
    ty = NUDI_CRAWL_Y + random(-7, 8);
  } else {
    tx = random(38, 202);
    ty = random(70, 160);
  }
  ntx = constrain(tx, NUDI_MINX, NUDI_MAXX);
  nty = constrain(ty, NUDI_MINY, NUDI_MAXY);
  nNextWander = ms + random(3000, 6200);
}

void updateNudi(uint32_t ms, float dt) {
  bool excited = (nExciteStart != 0 && (ms - nExciteStart) < TEASE_MS);
  if (nExciteStart != 0 && !excited) { nExciteStart = 0; nudiWanderAhead(ms); }

  int pi = pickNudiPellet();
  bool feeding = (pi >= 0);
  if (nFeedPrev && !feeding) { nudiWanderAhead(ms); nLock = -1; }
  nFeedPrev = feeding;

  const float sc = NUDI_SCALE;
  const float mu = NUDI_MOUTH_U * sc, mv = NUDI_MOUTH_V * sc;
  float moved = 0, tp = npitch, pitchRate = 0.12f;
  float glowT = 0.0f, swimT = 0.0f;

  if (feeding) {
    Pellet& p = pellets[pi];
    ndir = nAppDir;                 // 锁定方向与目标，避免逐帧左右翻转
    nExciteStart = 0;
    float tx = p.x - ndir * mu, ty = p.y - mv;
    float dxT = tx - nx, dyT = ty - ny;
    float dT = sqrtf(dxT * dxT + dyT * dyT);
    bool atFood = (dT < 3.0f) && (fabsf(nx + ndir * mu - p.x) < 6.0f) && (fabsf(ny + mv - p.y) < 6.0f);
    if (atFood) {
      if (nGulpStart == 0) nGulpStart = ms;
      uint32_t el = ms - nGulpStart;
      if (el > 110 && el < 250) { eatPellet(pi, ms); nGulpStart = 0; nLock = -1; }
      tp = 0.06f * gapeFrom(nGulpStart, ms);
      pitchRate = 0.16f;
      glowT = 0.25f;
    } else {
      nGulpStart = 0;
      float speed = NUDI_SWIM * 0.85f;
      if (dT < 26.0f) speed *= (0.22f + 0.78f * dT / 26.0f);
      tp = constrain(atan2f(-dyT, fabsf(dxT) + 10.0f), -0.42f, 0.42f);
      if (dT > 0.8f) {
        float step = speed * dt;
        if (step > dT) step = dT;
        nx += dxT / dT * step; ny += dyT / dT * step;
        moved = step;
      }
      swimT = 0.55f; glowT = 0.18f;
    }
  } else if (excited) {
    // 受惊离底：沿大椭圆轨道快速游动（位置直接由轨道给出，方向取切向）
    nGulpStart = 0; nLock = -1;
    nExRho += (0.92f - nExRho) * min(1.0f, dt * 2.6f);
    float s0 = sinf(nExTheta), c0 = cosf(nExTheta);
    float tanLen = sqrtf(84.0f * 84.0f * s0 * s0 + 62.0f * 62.0f * c0 * c0);
    nExTheta += NUDI_DART / (tanLen * (nExRho > 0.55f ? nExRho : 0.55f)) * dt;
    if (nExTheta > 6.2831853f) nExTheta -= 6.2831853f;
    float ox = nx, oy = ny;
    nx = 120.0f + 84.0f * nExRho * cosf(nExTheta);
    ny = 120.0f + 62.0f * nExRho * sinf(nExTheta);
    float vx = nx - ox, vy = ny - oy;
    moved = sqrtf(vx * vx + vy * vy);
    if (fabsf(vx) > 0.02f) ndir = (vx > 0) ? 1 : -1;
    tp = constrain(atan2f(-vy, fabsf(vx) + 1.5f), -0.85f, 0.85f);
    pitchRate = 0.16f;
    swimT = 1.0f; glowT = NUDI_GLOW * 1.5f;
    if (random(0, 26) == 0)
      spawnParticle(nx + random(-30, 31), ny + random(-14, 15), random(-4, 5) / 10.0f,
                    random(-5, 2) / 10.0f, -0.002f, random(16, 28), 160, 226, 180, false, (uint8_t)1);
  } else {
    nGulpStart = 0; nExRho = 1.0f;
    if (ms > nNextWander || (fabsf(nx - ntx) < 4.0f && fabsf(ny - nty) < 4.0f)) nudiWanderAhead(ms);
    bool swimming = (nty < NUDI_CRAWL_Y - 18.0f);
    swimT = swimming ? 0.65f : 0.08f;
    float dx = ntx - nx, dy = nty - ny;
    float dT = sqrtf(dx * dx + dy * dy);
    float speed = (swimming ? NUDI_SWIM * 0.62f : NUDI_CRUISE) * (st.hunger < 25 ? 0.7f : 1.0f);
    if (dT > 0.8f) {
      float step = speed * dt;
      if (step > dT) step = dT;
      nx += dx / dT * step; ny += dy / dT * step;
      moved = step;
      if (fabsf(dx) > 8.0f) ndir = (dx > 0) ? 1 : -1;
      tp = constrain(atan2f(-dy, fabsf(dx) + 8.0f), -0.55f, 0.55f);
    }
  }

  tp = constrain(tp, -0.85f, 0.85f);
  npitch += (tp - npitch) * pitchRate;
  if (nx < NUDI_MINX) nx = NUDI_MINX;
  if (nx > NUDI_MAXX) nx = NUDI_MAXX;
  if (ny < NUDI_MINY) ny = NUDI_MINY;
  if (ny > NUDI_MAXY) ny = NUDI_MAXY;

  nSpeed = moved / (dt > 0 ? dt : 0.04f);
  nSwim += (swimT - nSwim) * min(1.0f, dt * 2.4f);
  nGlow += (glowT - nGlow) * min(1.0f, dt * 3.0f);
  nClock += dt * 6.2831853f * (0.28f + 0.42f * min(nSpeed / 28.0f, 1.0f)
                               + 0.95f * nSwim + ((excited && !feeding) ? 0.85f : 0.0f));
  if (nClock > 6283.0f) nClock -= 6283.0f;
}

// ============================================================
// Web 处理
// ============================================================
void handleRoot() { server.send_P(200, "text/html", PAGE); }

const char* speciesName(uint8_t sp) {
  switch (sp) {
    case SP_KOI:   return "白蝴蝶鲤";
    case SP_BETTA: return "泰国斗鱼";
    case SP_GOBY:  return "黄金虾虎";
    case SP_JELLY: return "夜光水母";
    case SP_REEF:  return "小丑鱼与珊瑚礁";
    case SP_NUDI:  return "叶羊海蛞蝓";
  }
  return "赛博鱼缸";
}

void clearPellets() {
  for (int i = 0; i < MAX_PELLETS; i++) pellets[i].on = false;
}

void setSpecies(int id) {
  if (id < 0 || id >= SPECIES_COUNT) return;
  st.species = (uint8_t)id;
  clearPellets();
  kEating = false; bEating = false;
  kGulpStart = 0; bGulpStart = 0; bAirMode = false; bFlareUntil = 0; bFlare = 0;
  kExciteStart = 0; kExRho = 1.0f;
  kLock = -1; bLock = -1; kFeedPrev = false; bFeedPrev = false;
  gState = 0;
  gSifting = false; gGulpStart = 0; gHopPh = 0;
  kx = 120; ky = 108; kdir = 1; kpitch = 0.05f; ktx = 130; kty = 100;
  bx = 132; by = 108; bdir = 1; bpitch = 0.02f; btx = 132; bty = 104;
  gx = 118; gdir = 1; gpitch = 0.08f; gy = GOBY_PERCH_Y;
  // 夜光水母
  jx = 120; jy = 100; jpitch = 0; jvx = jvy = 0; jClock = 0; jGlow = 0;
  jWanderX = 120; jWanderY = 100; jLock = -1; jGulpStart = 0; jExciteStart = 0; jFeedPrev = false; jNextWander = 0;
  // 小丑鱼与珊瑚礁
  cExciteStart = 0; rExciteStart = 0; anClock = 0; coClock = 0;
  cf[0] = {104, 132, 0.02f, 104, 120, 0.0f, 0, 1, -1, 1, 0, 0, false, 0, 1.0f};
  cf[1] = {136, 136, 0.02f, 136, 126, 2.1f, 0, -1, -1, 1, 0, 0, false, 0, 1.0f};
  resetReefSchool();
  // 叶羊海蛞蝓
  nx = 120; ny = NUDI_CRAWL_Y; npitch = 0; ndir = 1; ntx = 140; nty = NUDI_CRAWL_Y;
  nClock = 0; nSpeed = 0; nGlow = 0; nSwim = 0; nExTheta = 0; nExRho = 1.0f;
  nNextWander = 0; nGulpStart = 0; nExciteStart = 0; nLock = -1; nAppDir = 1; nFeedPrev = false;
  setTheme(themeForSpecies(id));
  st.happy = min(100.0f, st.happy + 2.0f);
  saveState();
}

void handleAction() {
  String act = server.arg("act");
  if (act == "feed") {
    spawnFeed();
    String key = "feed_koi";
    if (st.species == SP_BETTA) key = "feed_betta";
    else if (st.species == SP_GOBY) key = "feed_goby";
    else if (st.species == SP_JELLY) key = "feed_jelly";
    else if (st.species == SP_REEF) key = "feed_reef";
    else if (st.species == SP_NUDI) key = "feed_nudi";
    server.send(200, "text/plain", actionToast(key));
    return;
  }
  if (act == "tease") {
    triggerTease();
    String key = "tease_koi";
    if (st.species == SP_BETTA) key = "tease_betta";
    else if (st.species == SP_GOBY) key = "tease_goby";
    else if (st.species == SP_JELLY) key = "tease_jelly";
    else if (st.species == SP_REEF) key = "tease_reef";
    else if (st.species == SP_NUDI) key = "tease_nudi";
    server.send(200, "text/plain", actionToast(key));
    return;
  }
  if (act == "bubbles") {
    st.bubbles = st.bubbles ? 0 : 1;
    saveState();
    server.send(200, "text/plain", st.bubbles ? "气泡已打开" : "气泡已关闭");
    return;
  }
  if (act == "species") {
    int id = server.hasArg("id") ? server.arg("id").toInt() : 0;
    setSpecies(id);
    String msg = "已换成 ";
    msg += speciesName(st.species);
    server.send(200, "text/plain", msg);
    return;
  }
  server.send(200, "text/plain", "ok");
}

void handleStatus() {
  char buf[48];
  snprintf(buf, sizeof(buf), "%d,%d,%d,%d,%lu",
           (int)st.species, (int)(st.hunger + 0.5f), (int)(st.happy + 0.5f),
           (int)st.bubbles, (unsigned long)st.feedCount);
  server.send(200, "text/plain", buf);
}

// ============================================================
// setup / loop
// ============================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.init(TFT_W, TFT_H, SPI_MODE0);
  tft.setSPISpeed(TFT_SPI_SPEED);
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(ST77XX_BLACK);

  if (!g.alloc()) {
    Serial.println("FRAMEBUFFER ALLOC FAILED");
    while (1) delay(1000);
  }
  // 背景帧优先放内部 RAM：PSRAM 整幅 memcpy 要 ~20ms，内部 RAM 只要 ~1ms
  bgBuf = (uint16_t*)heap_caps_malloc((size_t)TFT_W * TFT_H * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  bool bgInternal = (bgBuf != nullptr);
  if (!bgBuf) bgBuf = (uint16_t*)heap_caps_malloc((size_t)TFT_W * TFT_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (!bgBuf) {
    Serial.println("BG BUFFER ALLOC FAILED");
    while (1) delay(1000);
  }
  Serial.printf("bgBuf in %s, free heap %u, free psram %u\n", bgInternal ? "IRAM" : "PSRAM",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  loadState();
  // 按存档鱼种建立对应主题背景（淡水/深海/珊瑚礁）、暗场调校与水面相位帧，并拷入帧缓冲
  setTheme(themeForSpecies(st.species));
  if (st.species == SP_KOI) buildKoiSprites();
  else if (st.species == SP_BETTA) buildBettaSprites();
  else if (st.species == SP_GOBY) buildGobySprites();
  else if (st.species == SP_JELLY) buildJellySprites();
  else if (st.species == SP_REEF) { buildClownSprites(); buildChromiSprites(); buildAnemoneSprites(); buildCoralSprites(); }
  else if (st.species == SP_NUDI) buildNudiSprites();
  memset(pellets, 0, sizeof(pellets));
  memset(ripples, 0, sizeof(ripples));
  memset(particles, 0, sizeof(particles));
  kNextWander = bNextWander = 0;
  bNextAir = 0; gNextHop = 0; gNextSift = 0;
  jNextWander = 0; cExciteStart = 0; rExciteStart = 0; anClock = 0; coClock = 0;
  jx = 120; jy = 100; jpitch = 0; jvx = jvy = 0; jClock = 0; jGlow = 0; jLock = -1; jGulpStart = 0; jExciteStart = 0; jFeedPrev = false;
  jWanderX = 120; jWanderY = 100;
  cf[0] = {104, 132, 0.02f, 104, 120, 0.0f, 0, 1, -1, 1, 0, 0, false, 0, 1.0f};
  cf[1] = {136, 136, 0.02f, 136, 126, 2.1f, 0, -1, -1, 1, 0, 0, false, 0, 1.0f};
  resetReefSchool();
  nx = 120; ny = NUDI_CRAWL_Y; npitch = 0; ndir = 1; ntx = 140; nty = NUDI_CRAWL_Y;
  nClock = 0; nSpeed = 0; nGlow = 0; nSwim = 0; nExTheta = 0; nExRho = 1.0f;
  nNextWander = 0; nGulpStart = 0; nExciteStart = 0; nLock = -1; nAppDir = 1; nFeedPrev = false;

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID);
  server.on("/", handleRoot);
  server.on("/a", handleAction);
  server.on("/s", handleStatus);
  server.begin();
  startSpriteWarmup();

  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
}

void loop() {
  server.handleClient();

  uint32_t ms = millis();
  float dt = (ms - lastFrameMs) / 1000.0f;
  lastFrameMs = ms;
  if (dt > 0.1f) dt = 0.1f;

  // 状态缓慢衰减（鱼不会饿死）
  static uint32_t lastTick = 0;
  if (ms - lastTick >= 1000) {
    float dtS = (ms - lastTick) / 1000.0f;
    lastTick = ms;
    st.hunger = max(8.0f, st.hunger - 0.0035f * dtS);
    st.happy  = max(20.0f, st.happy - 0.0020f * dtS);
  }

  // BOOT 键：短按投喂；长按(>=1.2s)切换鱼种
  static bool bootLast = true;
  static uint32_t bootDownMs = 0;
  static bool bootHandled = false;
  bool bootNow = digitalRead(PIN_BOOT);
  if (bootLast && !bootNow) {
    bootDownMs = ms;
    bootHandled = false;
  } else if (!bootLast && !bootNow && !bootHandled && (ms - bootDownMs) >= 1200) {
    setSpecies((st.species + 1) % SPECIES_COUNT);
    bootHandled = true;
  } else if (!bootLast && bootNow) {
    if (!bootHandled) { spawnFeed(); }
    bootHandled = false;
  }
  bootLast = bootNow;

  // ---------- 更新 ----------
#ifdef AQUA_TEST_CYCLE
  // 出厂自测（编译时加 -DAQUA_TEST_CYCLE 才启用）：预热完成后每 13 秒轮换一次鱼种，
  // 依次自动 投喂(5s) → 逗它一下(9s)，用于串口核对五种场景的精灵构建与帧耗时
  {
    static uint32_t cycT = 0;
    static int cycPh = 0;
    if (cycT == 0) cycT = ms + 32000;
    if (ms >= cycT) {
      if (cycPh == 0) {
        int nx = (st.species + 1) % SPECIES_COUNT;
        setSpecies(nx);
        Serial.printf("TEST species -> %d (%s)\n", nx, speciesName(st.species));
        cycT = ms + 5000;
      } else if (cycPh == 1) {
        spawnFeed();
        Serial.println("TEST feed");
        cycT = ms + 4000;
      } else if (cycPh == 2) {
        triggerTease();
        Serial.println("TEST tease");
        cycT = ms + 4000;
      } else {
        cycPh = -1;
        cycT = ms + 5000;
      }
      cycPh++;
    }
  }
#endif

  updatePellets(ms, dt);
  if (st.species == SP_KOI) updateKoi(ms, dt);
  else if (st.species == SP_BETTA) updateBetta(ms, dt);
  else if (st.species == SP_GOBY) updateGoby(ms, dt);
  else if (st.species == SP_JELLY) updateJelly(ms, dt);
  else if (st.species == SP_REEF) { updateClown(ms, dt); updateChromi(ms, dt); }
  else { updateNudi(ms, dt); }

  // ---------- 渲染 ----------
  uint32_t tA = millis();
  beginFrameDirty();
  uint32_t tS0 = millis();
  drawSurface(ms);
  drawCaustics(ms);
  uint32_t tS1 = millis();
  drawDust(ms);
  drawBubbles(ms, st.bubbles != 0);
  // 左上角 HUD（饱食胶囊）画在鱼之前：让鱼游过左上角时盖在 HUD 之上，HUD 不再遮鱼
  drawHud(st.species, st.hunger);
  uint32_t tS2 = millis();

  float t = ms / 1000.0f;
  // 场景装饰（珊瑚礁主题：软珊瑚 + 海葵）：先于鱼绘制，贴近底部
  if (st.species == SP_REEF) {
    if (coralSpr.built != SPR_CORAL) buildCoralSprites();
    if (anemoneSpr.built != SPR_ANEMONE) buildAnemoneSprites();
    drawSwaySprite(coralSpr, REEF_CORAL_X, REEF_CORAL_Y, coClock, CORAL_SPR_N);
    drawSwaySprite(anemoneSpr, CLOWN_ANEMONE_X, CLOWN_ANEMONE_Y, anClock, ANEMONE_SPR_N);
  }

  // 沉降类颗粒先画（虾虎沉底虾粮 / 水母浮游生物）
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on) continue;
    if (p.kind == SP_GOBY) drawPelletFx(p.x, p.y, 3.0f, p.kind, t, i * 3 + 1);
    else if (p.kind == SP_JELLY) drawPelletFx(p.x, p.y, 2.2f, p.kind, t, i * 5 + 1);
    else if (p.kind == SP_NUDI) drawPelletFx(p.x, p.y, 2.8f, p.kind, t, i * 3 + 1);
  }

  if (st.species == SP_KOI) {
    float gape = gulpActive(kGulpStart, ms) ? gapeFrom(kGulpStart, ms) : 0.0f;
    float exc = (kExciteStart != 0 && (ms - kExciteStart) < TEASE_MS) ? 1.0f : 0.0f;
    drawKoiSprite(kx, ky, kdir, kpitch, kClock, gape, exc);
  } else if (st.species == SP_BETTA) {
    float gape = gulpActive(bGulpStart, ms) ? gapeFrom(bGulpStart, ms) : 0.0f;
    // 展鳍示威时缓慢游移 + 轻微俯仰摇摆（低频、小幅度，像悬停时肌肉绷紧的轻颤）
    float hx = sinf(ms * 0.0026f) * 3.2f * bFlare;
    float hy = sinf(ms * 0.0019f + 1.0f) * 2.0f * bFlare;
    float hw = sinf(ms * 0.0033f) * 0.11f * bFlare;
    drawBettaSprite(bx + hx, by + hy, bdir, bpitch + hw, bClock, bFlare, gape);
  } else if (st.species == SP_GOBY) {
    float gape = gulpActive(gGulpStart, ms) ? gapeFrom(gGulpStart, ms) : 0.0f;
    float blink = (gBlinkStart != 0 && ms - gBlinkStart < 170) ? 1.0f : 0.0f;
    drawGobySprite(gx, gy, gdir, gpitch, gClock, gape, blink);
  } else if (st.species == SP_JELLY) {
    drawJellySprite(jx, jy, jpitch, jClock, jGlow);
  } else if (st.species == SP_NUDI) {
    float gape = gulpActive(nGulpStart, ms) ? gapeFrom(nGulpStart, ms) : 0.0f;
    drawNudiSprite(nx, ny, ndir, npitch, nClock, nGlow, gape);
  } else {
    // 小丑鱼与珊瑚礁：光鳃鱼群在后，一对小丑鱼在前
    for (int i = 0; i < REEF_FISH_N; i++) {
      PetFish& f = rf[i];
      float bob = sinf(ms * 0.0026f + i * 2.1f) * 0.6f;
      drawChromiSprite(f.x, f.y + bob, f.dir, f.pitch, f.clock, 0.0f);
    }
    for (int i = 0; i < 2; i++) {
      PetFish& f = cf[i];
      float gape = gulpActive(f.gulpStart, ms) ? gapeFrom(f.gulpStart, ms) : 0.0f;
      float bob = sinf(ms * 0.0021f + i * 1.7f) * 0.8f;     // 悬停时轻微浮沉
      drawClownSprite(f.x, f.y + bob, f.dir, f.pitch, f.clock, gape);
    }
  }

  uint32_t tS3 = millis();
  // 浮水颗粒 + 涟漪（画在鱼前，像漂在水面：蝴蝶鲤浮粮 / 斗鱼颗粒 / 小丑鱼薄片）
  for (int i = 0; i < MAX_PELLETS; i++) {
    Pellet& p = pellets[i];
    if (!p.on || p.kind == SP_GOBY || p.kind == SP_JELLY || p.kind == SP_NUDI) continue;
    float pr = (p.kind == SP_KOI) ? 3.2f : (p.kind == SP_BETTA ? 2.2f : 2.6f);
    drawPelletFx(p.x, p.y, pr, p.kind, t, i * 5 + 2);
  }
  drawRipples(ms);
  drawParticles();
  endFrameDirty();

  // 整屏一次推送 + 固定 25 FPS
  uint32_t tB = millis();
  uint32_t tPush0 = millis();
  static uint32_t aBegin=0, aEnv=0, aFx=0, aFish=0, aTail=0;
  tft.startWrite();
  tft.setAddrWindow(0, 0, TFT_W, TFT_H);
  tft.writePixels(g.buf, (uint32_t)TFT_W * TFT_H, true, true);   // 缓冲已按大端存，直接整块发
  tft.endWrite();
  uint32_t tPush1 = millis();
  aBegin += tS0 - tA; aEnv += tS1 - tS0; aFx += tS2 - tS1; aFish += tS3 - tS2; aTail += tB - tS3;
  uint32_t used = tPush1 - ms;
  static uint32_t accPre = 0, accPush = 0, cntUsed = 0, tStat = 0;
  accPre += tB - tA; accPush += tPush1 - tPush0; cntUsed++;
  if (ms - tStat >= 5000) {
    Serial.printf("frame %u = begin %u env %u fx %u fish %u tail %u + push %u (n=%u)\n",
                  (unsigned)((accPre + accPush) / cntUsed), (unsigned)(aBegin / cntUsed), (unsigned)(aEnv / cntUsed),
                  (unsigned)(aFx / cntUsed), (unsigned)(aFish / cntUsed), (unsigned)(aTail / cntUsed),
                  (unsigned)(accPush / cntUsed), (unsigned)cntUsed);
    accPre = 0; accPush = 0; cntUsed = 0; tStat = ms;
    aBegin = aEnv = aFx = aFish = aTail = 0;
  }
  if (used < FRAME_MS) delay(FRAME_MS - used);
}
