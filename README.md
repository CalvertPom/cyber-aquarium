# 赛博鱼缸 CyberAquarium

把一小缸写实风格的热带鱼放在桌面，透过 45° 分光棱镜看起来像浮在半空；手机浏览器即可换鱼、投喂、逗它一下、开关气泡。白蝴蝶鲤、泰国斗鱼、黄金虾虎三种鱼各带一套贴合真实习性的动作和对应饲料，不需要 App 或云服务。ESP32-S3 + ST7789 彩屏 + 30 mm 分光棱镜，全程免焊接、杜邦线直插。

**[打开浏览器烧录](https://calvertpom.github.io/cyber-aquarium/) · [下载稳定固件](https://github.com/CalvertPom/cyber-aquarium/releases/latest) · [详细烧录说明](FLASHING.md) · [从买到玩（图文指引）](docs/从买到玩.html)**

![赛博鱼缸游戏界面：棱镜屏幕画面与手机网页控制台](docs/images/ui-overview.png)

当前稳定版 **V1**，已在 ESP32-S3 N16R8 + 1.54 英寸 ST7789 240×240 上实机验证，帧缓冲整屏推送、固定 25 FPS，画面稳定不闪烁。

## 可以做什么

- **写实风格的鱼**：三条鱼的形象来自写实参考图，经抠图、缩放与脊柱行波变形后预渲染成相位帧精灵（蝴蝶鲤 24 帧、斗鱼 16 帧摆动 + 6 帧展鳍、虾虎 12 帧），板端逐帧 blit，游动时身体起伏、尾鳍摆动，游动、转向、停稳都是连续插值，不再逐帧跳变。
- **三种鱼、三套习性**：
  - **白蝴蝶鲤**：白身长鳍，性情温和，在中上层缓慢巡游；浮水鱼粮撒在水面并荡开涟漪，它从一侧斜着抬头到水面一口口吞下（每颗 +18 饱食、+6 心情）。
  - **泰国斗鱼**：蓝底红边半月大尾，悬停在水面附近；吃浮在水面的斗鱼颗粒，吃饱后或被「逗它一下」时张开大尾鳍示威（展鳍仍有缓慢尾摆与轻微俯仰），每隔 7–13 秒浮到水面换一口气（迷鳃鱼习性）。
  - **黄金虾虎**：黄身冰蓝斑点，底栖，用胸鳍支在沙面上歇息；会低头拱沙扬起细沙、偶尔短距蹦跳；沉底虾粮从水面慢慢沉到沙面后才快速蹦过去一口吞掉，平时还会眨眼。
- **逗它一下**：每种鱼展示招牌动作——蝴蝶鲤沿椭圆轨道兴奋摆尾巡游约 2.6 秒并吐泡泡；斗鱼张开大尾鳍示威约 2.4 秒；虾虎原地连跳两下、扬起细沙。
- **换鱼**：网页顶部三张鱼卡或开发板 BOOT 键长按切换，换鱼时清空当前颗粒并记住选择（保存在闪存里，断电重开仍是上次的鱼）。
- **气泡开关**：左侧气石持续冒出一串气泡，网页可随时开关。
- **手机网页互动**：全部页面资源嵌在固件里，无 App、无云服务。状态栏显示当前鱼种、饱食度与心情；页面中央的鱼图与板端是同一帧固件画面；底部 HUD 左上角为物种色点 + 饱食条。
- **不会饿死**：长时间不喂只是饱食度下降（最低 8%，低于 25% 时游得略慢），喂食即恢复；心情最低 20%。

![三种鱼：白蝴蝶鲤、泰国斗鱼、黄金虾虎](docs/images/species.png)

## 硬件与接线

预编译固件针对 **ESP32-S3 N16R8（16MB Flash / 8MB OPI PSRAM）** 和 **ST7789 SPI 240×240**。不是通用 ESP32 固件，不适用于 SSD1306 OLED 或 10P 排线屏。屏幕需为**已焊排针的 8 针模块**，板子需为**已焊排针**版本，靠母对母杜邦线直插，无需电烙铁。

| 屏幕标识 | ESP32-S3 引脚 |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| BL | 3V3 |
| SCL / SCK | GPIO12 |
| SDA / MOSI | GPIO11 |
| RST | GPIO8 |
| DC | GPIO9 |
| CS | GPIO10 |

**断电后接线。** BL 与 VCC 可以共用 3V3，GND 必须接 GND；这里的 SDA/SCL 是 **SPI 数据/时钟**，不是 I²C。本接线与 Pocket Reef / CyberSheep / CyberIsland 实机验证一致，已烧过它们的板子无需重插线。另需 30×30 mm 5:5 半透半反分光棱镜与一根**能传数据的 Type-C 线**（普通充电版只有供电线芯，灯会亮但电脑认不到 COM 口）。

## 直接烧录

1. 断电按表接好 8 根线，用能传数据的 Type-C 线连接开发板标 **COM** 的接口与电脑。
2. 电脑 Chrome / Edge 打开 **[烧录页面](https://calvertpom.github.io/cyber-aquarium/)**，选择串口并安装。首次安装可清空旧数据；更新现有鱼缸时不要勾选清空数据，以保留存档。
3. 烧录后等待启动（首次给当前鱼种构建精灵约 3–8 秒），手机连接热点 **CyberAquarium**（开放网络，无密码）。
4. 手机浏览器打开 **http://192.168.4.1/** ，点「投喂 · 浮水鱼粮」看蝴蝶鲤抬头吃食；顶部鱼卡可随时换成斗鱼或虾虎。

浏览器烧录需要电脑 Web Serial 支持；iPhone Safari 可用于互动，不用于 USB 烧录。也可下载 Release 中的一键包并按 [FLASHING.md](FLASHING.md) 用 Windows 双击 `一键烧录.bat` 烧录。

![棱镜屏幕画面：白蝴蝶鲤在水族箱中巡游](docs/images/screen-scene.png)

![手机网页控制台](docs/images/web-ui.png)

## 从源码编译

安装 Arduino CLI，使用下列已验证版本：

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.2.1
arduino-cli lib install "Adafruit GFX Library@1.13.0" "Adafruit ST7735 and ST7789 Library@1.12.0" "Adafruit BusIO@1.17.4"
python3 scripts/build.py
```

构建使用 `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app`：`huge_app` 让体积检查按大应用放行，实际烧入的分区表取自草图目录内的 `aquarium/partitions.csv`（app0/app1 各 4MB，同时保留 NVS 0x9000 与 OTA 数据区 0xE000，固件约 1.65MB）。也可在 Arduino IDE 中打开 `aquarium/aquarium.ino`（主文件名必须与文件夹一致），开发板选 ESP32S3 Dev Module、16MB Flash、OPI PSRAM、Partition Scheme 选 Huge APP、USB CDC On Boot Disabled，上传速率设为 115200，然后编译上传。国内网络若 GitHub 拉取板卡包缓慢，可把索引换成 `https://arduino.me/packages/esp32.json` 镜像。

修改网页（`web.h`）后必须重新编译并刷新手机网页才能加载新页面；更换 GPIO、屏幕驱动或尺寸时需自行适配 `config.h` 并重新编译。调整鱼的显示大小改 `config.h` 的 `KOI_SCALE / BETTA_SCALE / GOBY_SCALE`（缩放变了 `sprite.h` 的精灵包围盒与 `KOI_MOUTH_*` 嘴部坐标需同步换算）；调整摆尾幅度改 `sprite.h` 中各鱼的 `amp / th0`。

## 测试与检查

```sh
python3 scripts/test.py
```

检查源码关键定义、8 针接线一致性、网页端点、文档与固件清单完整性。使用 `python3 scripts/flash.py --port COM3 --dry-run` 可只打印将要执行的烧录命令，不接触开发板。

## 常见问题

- **电脑找不到 COM 口：**优先确认 Type-C 线是「传数据版」而非「普通充电版」，并插板子标 `USB` 或 `COM` 的接口；在设备管理器展开「端口 (COM 和 LPT)」，或用 `pnputil /enum-devices /connected` 生成插拔前后两份清单再 `fc` 对比，新增的 `USB 串行设备 (COMx)` / `USB-SERIAL CH340 (COMx)` 中的数字即端口号。
- **屏幕不亮或花屏：**先断电核对 8 根线与供电；若长杜邦线在 40 MHz 下花屏，把 `config.h` 的 `TFT_SPI_SPEED` 降到 `20000000` 或 `10000000` 后重烧。
- **有画面但手机搜不到热点：**断电 5 秒重插；仍不行时按住 BOOT 再上电，等待 2 秒后松开。若之前烧过别的 SoftAP 固件，工厂合并镜像会一并覆盖 NVS。
- **开机黑屏几秒才出画面：**开机时会先为上次选中的鱼种构建相位精灵（约 3–8 秒），完成前屏幕全黑属正常；其余两种鱼随后在后台预热，切换时即时可用。
- **画面在棱镜下不够立体：**棱镜与屏幕约 45°，缓慢转动找虚像最亮最清晰的角度；环境光太强会冲淡虚像，建议在稍暗环境观看。四周贴黑胶布遮住屏幕发光边缘可增强悬浮感。
- **网页点了没反应：**手机必须连 `CyberAquarium` 热点并打开 `http://192.168.4.1/`；更新固件后请下拉刷新网页，避免加载到旧缓存。
- **BOOT 键怎么用：**短按（<1.2 秒）投喂当前鱼；长按（≥1.2 秒）按 蝴蝶鲤 → 斗鱼 → 虾虎 顺序切换鱼种，不用手机也可操纵。

网页接口：`/a?act=feed`、`/a?act=tease`、`/a?act=bubbles`、`/a?act=species&id=0|1|2`、`/s`（返回 `鱼种,饱食度,心情,气泡开关,累计投喂次数`）。更多实现细节见 [技术说明](aquarium/README.md)，从买件到开玩的新手向图文指引见 [从买到玩](docs/从买到玩.html)。现有固件不实现 OTA、账号系统或云同步。

## 开源许可

本项目原创部分采用 [MIT](LICENSE)。Adafruit 字体、Arduino-ESP32、ESP-IDF、ESP Web Tools 等依赖保留各自许可证，见 [第三方说明](THIRD_PARTY_NOTICES.md)。这是独立实现，不含其他创作者的原版源码、精灵图或 UI 素材。
