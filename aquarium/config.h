#pragma once
#include <Arduino.h>

// ============================================================
// 赛博鱼缸 CyberAquarium —— 接线与已验证的 Pocket Reef / CyberSheep 完全一致
// ============================================================
#define TFT_SCLK   12
#define TFT_MOSI   11
#define TFT_DC      9
#define TFT_RST     8
#define TFT_CS     10
#define TFT_BL     -1
#define PIN_BOOT    0      // BOOT 键：短按投喂 / 长按(>=1.2s)切换鱼种

#define TFT_W      240
#define TFT_H      240
#define TFT_ROTATION 0
#define TFT_SPI_SPEED 40000000
#define FRAME_MS      40   // 固定 25 FPS

// 鱼体屏幕缩放（精灵帧按此比例预渲染；改这里需重建精灵）
#define KOI_SCALE     0.72f
#define KOI_SPR_N     24
#define BETTA_SCALE   0.66f
#define BETTA_SPR_N   16
#define BETTA_SPR_FLARE 6     // 展鳍相位帧（与普通摆动帧同套，追尾鳍摆动，避免定格）
#define GOBY_SCALE    0.80f
#define GOBY_SPR_N    12
#define JELLY_SCALE   0.78f
#define JELLY_SPR_N   16
#define CLOWN_SCALE   0.70f
#define CLOWN_SPR_N   16
#define CHROMI_SCALE  0.62f
#define CHROMI_SPR_N  12
#define ANEMONE_SCALE 0.78f
#define ANEMONE_SPR_N 8
#define CORAL_SCALE   0.82f
#define CORAL_SPR_N   8

// 嘴部本地坐标（未缩放，单位=贴图显示像素；实际偏移 = 本地坐标 × 对应 SCALE）
#define KOI_MOUTH_U   56.0f
#define KOI_MOUTH_V    6.0f
#define BETTA_MOUTH_U 50.0f
#define BETTA_MOUTH_V -1.0f
#define GOBY_MOUTH_U  48.0f
#define GOBY_MOUTH_V   3.0f
#define CLOWN_MOUTH_U 44.0f
#define CLOWN_MOUTH_V  0.0f
#define CHROMI_MOUTH_U 30.0f
#define CHROMI_MOUTH_V  0.0f

#define AP_SSID "CyberAquarium"

// 鱼种 / 生态主题
enum Species { SP_KOI = 0, SP_BETTA = 1, SP_GOBY = 2, SP_JELLY = 3, SP_CLOWN = 4, SP_REEF = 5, SPECIES_COUNT = 6 };

// 食物：浮水/沉底/浮游/薄片/珊瑚微粒
#define MAX_PELLETS  6
#define MAX_RIPPLES  6
#define MAX_PARTICLES 48
#define GULP_MS      360    // 吞食张嘴时长
#define TEASE_MS     2600   // 「逗一逗」兴奋时长

#define BSWAP16(v) ((uint16_t)(((uint16_t)(v) >> 8) | ((uint16_t)(v) << 8)))
#define STATE_MAGIC  0x41515541UL   // "AQUA"

struct State {
  uint32_t magic;
  uint8_t  species;      // 0 蝴蝶鲤 1 斗鱼 2 虾虎 3 夜光水母 4 双小丑鱼 5 珊瑚礁
  uint8_t  bubbles;      // 气石气泡开关
  uint32_t feedCount;
  float    hunger;       // 0-100，鱼不会饿死，低了游得慢/少动
  float    happy;        // 0-100
};

// ---------- 行为参数 ----------
#define KOI_HOME_X    120.0f
#define KOI_MINX       84.0f
#define KOI_MAXX      156.0f
#define KOI_MINY       64.0f
#define KOI_MAXY      150.0f
#define KOI_CRUISE     19.0f
#define KOI_DART       60.0f
#define KOI_SURFACE_Y  17.0f
// 「逗它一下」兴奋绕游的椭圆轨道（屏幕坐标）
#define KOI_EX_CX     120.0f
#define KOI_EX_CY     106.0f
#define KOI_EX_RX      46.0f
#define KOI_EX_RY      22.0f

#define BETTA_MINX    104.0f
#define BETTA_MAXX    160.0f
#define BETTA_MINY     88.0f
#define BETTA_MAXY    134.0f
#define BETTA_CRUISE   11.0f
#define BETTA_DART     46.0f
#define BETTA_SURFACE_Y 16.0f

#define GOBY_MINX      58.0f
#define GOBY_MAXX     178.0f
#define GOBY_PERCH_Y  190.0f
#define GOBY_HOP_MS    420
#define GOBY_SIFT_MS  1500

// ---------- 夜光水母 ----------
#define JELLY_MINX     44.0f
#define JELLY_MAXX    196.0f
#define JELLY_MINY     50.0f
#define JELLY_MAXY    164.0f
#define JELLY_OUT_VY   34.0f
#define JELLY_HZ       0.46f     // 静止脉动频率
#define JELLY_HZ_FEED  0.74f
#define JELLY_HZ_EX    1.20f
#define JELLY_MOUTH_V -33.6f     // 伞盖中心本地 v（贴图坐标，未缩放）
// ---------- 双小丑鱼 + 海葵 ----------
#define CLOWN_ANEMONE_X 120.0f
#define CLOWN_ANEMONE_Y 177.0f
#define CLOWN_HOME_X    120.0f
#define CLOWN_HOME_Y    122.0f
#define CLOWN_MINX      34.0f
#define CLOWN_MAXX     206.0f
#define CLOWN_MINY      20.0f
#define CLOWN_MAXY     168.0f
#define CLOWN_CRUISE    13.0f
#define CLOWN_DART      42.0f
// ---------- 珊瑚礁 ----------
#define REEF_ANEMONE_X  72.0f
#define REEF_ANEMONE_Y 184.0f
#define REEF_CORAL_X   188.0f
#define REEF_CORAL_Y   186.0f
#define REEF_CX        120.0f
#define REEF_CY        110.0f
#define REEF_EX_RX      46.0f
#define REEF_EX_RY      24.0f
#define REEF_MINX       44.0f
#define REEF_MAXX      196.0f
#define REEF_MINY       56.0f
#define REEF_MAXY      158.0f
#define REEF_CRUISE     15.0f
#define REEF_DART       52.0f
#define REEF_FISH_N      3
