# 烧录说明

仅适用于 ESP32-S3 N16R8 + ST7789 SPI 240×240，8 针 GPIO 接线见 [README](README.md#硬件与接线)。

![赛博鱼缸界面](images/ui-overview.png)

## 方式 A：浏览器（推荐）

电脑 Chrome / Edge 打开 https://calvertpom.github.io/cyber-aquarium/ 。插入**能传数据**的 Type-C 线（板子标 `COM` 的接口），点击安装按钮并选择串口。ESP Web Tools 会校验芯片家族，但不能替你识别屏幕型号、接线或 PSRAM 规格。固件使用固定的 16MB Flash / 8MB OPI PSRAM 配置。

首次安装可清空旧数据。更新现有鱼缸时，取消「清空设备」选项，四段固件写入不会覆盖 NVS 区域。

## 方式 B：Windows 免 Python 一键包

从 [Releases](https://github.com/CalvertPom/cyber-aquarium/releases/latest) 下载 `cyber-aquarium-firmware.zip` 并解压，保持 `一键烧录.bat`、`esptool.exe`、`cyberaquarium-merged-16MB.bin` 在同一文件夹：

1. 断电按表接好 8 根线，用数据线连接电脑与板子 `COM` 口。
2. 双击 `一键烧录.bat`，输入设备管理器里的 COM 口号（默认 `COM3`），等待约 1.5 分钟。
3. 若长时间停在 `Connecting....`，按住板子 `BOOT` 键不放，看到开始传输再松手。

**一键包使用工厂合并镜像写入 `0x0`，会覆盖 NVS 存档**，适合新板或全新初始化；已有鱼缸想保留当前选择、饱食度与气泡开关，请用方式 A 或方式 C。

## 方式 C：下载后使用 Python

从 Releases 下载并解压 `cyber-aquarium-firmware.zip`，进入解压目录：

```sh
python3 -m pip install "esptool==5.3.0"
python3 scripts/flash.py --port /dev/cu.usbmodemXXXX
```

Windows 使用 `py -m pip install "esptool==5.3.0"`，然后 `py scripts/flash.py --port COM3`。串口名称用实际设备替换。脚本先校验 `docs/firmware/SHA256SUMS`，再按 ESP32-S3 的四个偏移分段写入，默认保留 NVS。需要清空旧存档时追加 `--erase`；`--dry-run` 只打印将要执行的命令，不接触开发板。

连接失败时关闭占用串口的监视器；必要时按住 BOOT → 短按 RST → 等 2 秒松开 BOOT，再试一次。

## 方式 D：工厂合并镜像

也可下载 `cyberaquarium-merged-16MB.bin`，用 esptool 写入 **0x0**：

```sh
python3 -m esptool --chip esp32s3 --port PORT --baud 115200 write_flash -z 0x0 cyberaquarium-merged-16MB.bin
```

**合并镜像会覆盖中间的数据区域（含 NVS），适合新板/全新初始化。保留现有存档请使用方式 A 或 C。** `aquarium.bin` 只是应用分段，不能当作工厂镜像写入 `0x0`。

## 首次启动

手机连接 **CyberAquarium**（开放网络，无密码），访问 http://192.168.4.1/ 。热点是本地连接，没有互联网，手机提示「无互联网 / 仅局域网」属正常，请选择保持连接。开机后会先花约 3–8 秒构建当前鱼种的相位精灵（期间屏幕全黑；水母约 3 秒，蝴蝶鲤、斗鱼最久约 7–8 秒，小丑鱼与珊瑚礁要同时建小丑鱼、光鳃鱼、海葵、软珊瑚四套约 6 秒，舞娘海蛞蝓约 4 秒），随后画面出现；顶部六张鱼卡可切换白蝴蝶鲤 / 泰国斗鱼 / 黄金虾虎 / 夜光水母 / 小丑鱼与珊瑚礁 / 舞娘海蛞蝓，背景会随选择在淡水、深海、珊瑚礁三套主题间切换，其余精灵与造景会在后台预热。

浏览器烧录使用 [ESP Web Tools](https://esphome.github.io/esp-web-tools/)，网页安装依赖在线加载工具；固件里的控制台页面则完全本地运行。
