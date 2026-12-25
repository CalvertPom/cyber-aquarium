@echo off
chcp 936 >nul 2>nul
setlocal
cd /d "%~dp0"
title 赛博鱼缸 CyberAquarium · 一键烧录

echo ============================================
echo   赛博鱼缸 CyberAquarium · 一键烧录
echo ============================================
echo.
echo 烧录前请确认：
echo   1. 已断电按接线表接好 8 根杜邦线
echo   2. 用"能传数据"的 Type-C 线插板子标 COM 的接口
echo   3. 另一端插电脑 USB 口，板子电源灯亮
echo.
set "PORT=COM3"
set /p "PORT=请输入设备管理器里的 COM 口号，例如 COM3，直接回车默认 COM3："
set "PORT=%PORT: =%"
if "%PORT%"=="" set "PORT=COM3"
set "ESPTOOL=%~dp0esptool.exe"
set "IMAGE=%~dp0cyberaquarium-merged-16MB.bin"
if not exist "%ESPTOOL%" (
  echo.
  echo [错误] 找不到 esptool.exe 。请先把压缩包全部解压到任意文件夹，再双击解压出来的 一键烧录.bat 。
  pause
  exit /b 1
)
if not exist "%IMAGE%" (
  echo.
  echo [错误] 找不到 cyberaquarium-merged-16MB.bin 。请先把压缩包全部解压到任意文件夹，再双击解压出来的 一键烧录.bat 。
  pause
  exit /b 1
)
echo.
echo 正在烧录到 %PORT% ，全程约 1.5 分钟……
echo 若长时间停在 Connecting....，请按住板子 BOOT 键不放，看到开始传输再松手。
echo.
"%ESPTOOL%" --chip esp32s3 --port %PORT% --baud 115200 write_flash -z 0x0 "%IMAGE%"
if errorlevel 1 (
  echo.
  echo [失败] 请检查 COM 口号、数据线、BOOT 键，并打开《赛博鱼缸-从买到玩.html》故障速查表。
  pause
  exit /b 1
)
echo.
echo ============================================
echo   烧录完成！可以开始玩了
echo   手机 WiFi 连接热点 CyberAquarium，无密码
echo   浏览器打开 http://192.168.4.1/
echo ============================================
pause
