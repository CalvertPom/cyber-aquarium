# 赛博鱼缸 CyberAquarium

ESP32-S3-N16R8 + 1.54 英寸 ST7789 240×240 + 30 mm 分光棱镜上的写实风伪全息水族箱。三条鱼可随手切换：白蝴蝶鲤、泰国斗鱼、黄金虾虎；手机浏览器即可换鱼、投喂对应饲料、逗它一下、开关气泡。鱼不会饿死，状态保存在 NVS。

## 已实现

- **写实水景**：`photo.h` 内嵌 240×240 水景背景（水面波光、水下光束与焦散、砂石、水草与礁石），启动时拷贝到内部 RAM 的 `bgBuf` 并按棱镜亮度掩膜 `darkenForPrism()` 压暗边缘，保证分光棱镜下像悬浮在暗场里。
- **写实鱼体**：三条鱼的贴图来自写实参考图（2× 超采样，RGB565 + alpha），入固件前完成抠图、alpha 加权缩放与颜色外扩；板端按「脊柱行波 + 尾段绕尾柄旋转」对贴图做网格变形，预渲染成相位帧精灵放入 PSRAM：
  - 蝴蝶鲤 24 帧（`KOI_SPR_N`）、虾虎 12 帧（`GOBY_SPR_N`）；
  - 斗鱼 16 帧摆动 + 6 帧展鳍相位帧（`BETTA_SPR_FLARE`，展鳍时尾鳍仍随相位摆动，不再定格单帧）。
  - 精灵为自适应超采样（缩放 <0.90 时 3×3，否则 2×2）；开机先同步构建上次鱼种（约 3–8 秒，期间黑屏），随后 `startSpriteWarmup()` 在 core0 后台预热另外两条鱼，切换即时可用。
- **行为与习性**（`aquarium.ino`）：
  - `updateKoi`：中上层巡游；喂食时用 `pickKoiPellet()` 锁定一颗浮粮（同侧优先），按站位几何反解目标点、按到站距离减速、俯仰从路径方向渐变到进食仰角 0.34 rad，到达站位且嘴对颗粒才张嘴吞下（110–250ms 吞咽）；吃完/退出进食沿当前朝向选前方漫游点；「逗它一下」沿椭圆轨道（`KOI_EX_CX/CY/RX/RY`）以切线方向绕游 2.6 秒并吐泡泡。
  - `updateBetta`：悬停水面附近；喂食同样锁定颗粒（`pickBettaPellet()`）、到站张嘴，吃完展鳍约 1.9 秒；「逗它一下」展鳍约 2.4 秒，期间精灵走 6 帧展鳍相位动画并叠加低频小幅游移（±1.4px）与俯仰轻摆；每 7–13 秒进入换气状态浮到水面吞气（迷鳃鱼习性），偶尔自发展鳍。
  - `updateGoby`：用胸鳍支在沙面（`GOBY_PERCH_Y`）歇息，定时低头拱沙扬细沙（1.5 秒）、短距蹦跳（`GOBY_HOP_MS`，3Hz 逐帧累加相位）、眨眼；沉底虾粮从水面缓慢下沉并左右微漂，落沙后它连蹦带跑赶到并一口吞掉，吃完高兴轻跳约 0.9 秒；「逗它一下」原地连跳两下并扬沙。
- **喂食控制**：`spawnFeed()` 每次按当前鱼种撒 3 颗对应饲料（浮粮 / 斗鱼颗粒 / 沉底虾粮，总上限 `MAX_PELLETS=6`），落点按鱼种限制在中间可达区域；进食每颗 +18 饱食、+6 心情，「逗它一下」+5 心情；换鱼会清空未吃完的饲料。
- **稳定帧率**：`canvas.h` 的 `FrameCanvas` 为 240×240 内部 RAM 帧缓冲，所有绘制先写 RAM，最后一帧一次 `writePixels()` 整屏推送（40 MHz SPI，推送约 26ms），固定 25 FPS（`FRAME_MS=40`），实测帧耗时 30–34ms。
- **增量刷新**：整屏推送前用脏区列表（`markDirty / restoreRect`，HUD 与水面区域用 `restoreSurfaceRect`）从 `bgBuf` 与 16 帧水面相位帧恢复，静态区域不重绘；水面 18 行预渲染 16 帧循环（周期 3.696 秒），焦散 200ms 缓存。
- **动态层**：气泡串（可开关）、水下浮尘、涟漪、颗粒闪光、吞食/扬沙/吐泡泡粒子、左上角物种色点 + 饱食条 HUD。
- **NVS 存档**：命名空间 `aqua`、键 `st`，保存鱼种、气泡开关、累计投喂次数、饱食度与心情（`STATE_MAGIC` 校验）；饱食度每秒缓慢下降但下限 8%，心情下限 20%，鱼不会饿死。

## 接线（与 Pocket Reef / CyberSheep / CyberIsland 一致，免重插）

| 屏幕 | ESP32-S3 |
|---|---|
| GND | GND |
| VCC / BL | 3V3 |
| SCL / SCK | GPIO12 |
| SDA / MOSI | GPIO11 |
| RST | GPIO8 |
| DC | GPIO9 |
| CS | GPIO10 |

## 网页接口

- `/`：网页控制台（`web.h` 内的 `PAGE`，三张鱼图直接使用固件同算法渲染的 240×240 PNG）
- `/a?act=feed`：给当前鱼投喂 3 颗对应饲料
- `/a?act=tease`：逗它一下（各鱼招牌动作）
- `/a?act=bubbles`：切换气石气泡
- `/a?act=species&id=0|1|2`：切换鱼种（0 蝴蝶鲤 1 斗鱼 2 虾虎）
- `/s`：返回 `鱼种,饱食度,心情,气泡开关,累计投喂次数`

## BOOT 键

短按（<1.2 秒）投喂当前鱼；长按（>=1.2 秒）按 蝴蝶鲤 → 斗鱼 → 虾虎 顺序切换鱼种。

## 文件结构

| 文件 | 作用 |
|---|---|
| `aquarium.ino` | 主程序：状态与存档、投喂/逗弄触发、三种鱼的行为、网页接口、渲染与推送主循环 |
| `config.h` | 引脚、SPI 速率、帧率、鱼体缩放与嘴部坐标、行为参数、喂食上限、NVS 魔数 |
| `canvas.h` | `FrameCanvas` 内存帧缓冲（大端 RGB565 存储，直接整块推送） |
| `graphics.h` | 背景构建与棱镜压暗、水面相位帧、焦散、浮尘、气泡、涟漪、颗粒、HUD、脏区增量恢复 |
| `sprite.h` | 鱼体网格变形、相位帧精灵构建（含展鳍帧）、blit 与张嘴/眨眼绘制、后台预热 |
| `photo.h` | 自动生成的背景与三条鱼贴图（RGB565 + alpha） |
| `web.h` | 手机控制台页面（含 base64 内嵌的固件同款渲染图）与 `actionToast()` 文案 |
| `partitions.csv` | 实际分区表：app0/app1 各 4MB，保留 NVS 0x9000 与 OTA 数据区 0xE000 |

## 编译

Arduino IDE 或 arduino-cli，板卡 `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app`（huge_app 让体积检查放行），依赖 Adafruit GFX 1.13.0、Adafruit ST7735/ST7789 1.12.0、Adafruit BusIO 1.17.4。主文件 `aquarium.ino` 必须与文件夹同名；草图目录内的 `partitions.csv` 会在 prebuild 时被复制为实际分区表（app0/app1 各 4MB，保留 NVS 0x9000 与 otadata 0xE000），固件约 1.65MB（占 app 分区 40%）。若换长杜邦线后花屏，把 `config.h` 的 `TFT_SPI_SPEED` 降到 `20000000` 或 `10000000`。关键参数集中在 `config.h`：热点名 `AP_SSID`、`KOI_SCALE / BETTA_SCALE / GOBY_SCALE` 显示大小、`KOI_MOUTH_* / BETTA_MOUTH_* / GOBY_MOUTH_*` 嘴部本地坐标、各鱼活动范围与速度、`TEASE_MS`、`GULP_MS`、`MAX_PELLETS`。摆尾幅度改 `sprite.h` 中各鱼 `FishTex` 的 `amp / th0 / cyc`；改变缩放比例时 `sprite.h` 的建造包围盒（`buildKoiSprites` 等）与嘴部坐标需同步换算。
