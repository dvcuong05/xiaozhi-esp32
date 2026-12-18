@echo off
chcp 65001 > nul
title XiaoZhi ESP32 - Serial Monitor
echo ========================================================
echo             XIAOZHI ESP32 - SERIAL MONITOR
echo ========================================================

:: 1. Chuyen ve thu muc goc repo
cd /d "%~dp0"

:: 2. Nap moi truong ESP-IDF 6.1 (theo dung duong dan tren may cua ban)
set "IDF_EXPORT=C:\esp\v6.1\esp-idf\export.bat"
set "IDF_TOOLS_PATH=C:\Espressif"
set "PYTHONUTF8=1"

if not exist "%IDF_EXPORT%" (
    echo [LOI] Khong tim thay file export tai: %IDF_EXPORT%
    echo Vui long kiem tra lai duong dan esp-idf tren o C:
    pause
    exit /b 1
)

call "%IDF_EXPORT%"

:: 3. Chon cong COM: tham so dau tien > bien TARGET_PORT > mac dinh COM6
:: Vi du: kynangso-monitor.bat COM16
:: AUTO khong the dung --no-reset vi IDF Monitor can port cu the cho tuy chon nay.
if not "%~1"=="" set "TARGET_PORT=%~1"
if not defined TARGET_PORT set "TARGET_PORT=COM6"

if /I "%TARGET_PORT%"=="AUTO" (
    echo [INFO] Che do: Tu dong nhan dien cong COM [Auto-detect]...
    set "PORT_PARAM="
    set "NO_RESET_PARAM="
    echo [CANH BAO] AUTO khong ho tro --no-reset, robot co the reset mot lan khi mo monitor.
) else (
    echo [INFO] Che do: Co dinh tren cong %TARGET_PORT%
    set "PORT_PARAM=-p %TARGET_PORT%"
    set "NO_RESET_PARAM=--no-reset"
)

:: IDF Monitor giai ma backtrace bang ELF, khong phai sdkconfig hien tai.
:: Tim truc tiep duong dan source board trong ELF de phat hien ELF Super Mini cu.
if exist "build\xiaozhi.elf" (
    findstr /M /C:"kynangso-robot-s3-super-mini" "build\xiaozhi.elf" > nul
    if not errorlevel 1 echo [CANH BAO] ELF hien tai chua symbol S3 Super Mini. Backtrace co the bi giai ma sai cho robot N16R8.
)

:: 4. Mo Serial Monitor, khong nap firmware
echo.
echo ========================================================
echo Dang mo Serial Monitor tren ESP32-S3, khong nap firmware...
if defined NO_RESET_PARAM echo [INFO] Da bat --no-reset de tranh reset do DTR/RTS khi mo COM.
echo [*] Meo: Nhan [Ctrl + ]] de thoat khoi man hinh Monitor
echo ========================================================
echo.

idf.py %PORT_PARAM% monitor %NO_RESET_PARAM%

:: 5. Kiem tra ma loi tra ve
if %ERRORLEVEL% neq 0 (
    echo.
    echo ========================================================
    echo [THAT BAI] Qua trinh nap firmware hoac mo port bi loi!
    echo ========================================================
    pause
)
