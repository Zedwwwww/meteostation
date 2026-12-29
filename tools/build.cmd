@echo off
rem Build an ESP8266_RTOS_SDK project using the D:\ESP8266 toolchain.
rem Usage: build.cmd <project_dir> [make target, default: all]
setlocal
set "PROJ=%~1"
if "%PROJ%"=="" set "PROJ=D:\ESP8266\projects\meteostation"
set "TARGET=%~2"
if "%TARGET%"=="" set "TARGET=all"
set "MSYSTEM=MINGW32"
set "BATCH_BUILD=1"
"D:\ESP8266\msys64\usr\bin\bash.exe" -lc "source /d/ESP8266/tools/env.sh; P=$(cygpath -u '%PROJ%'); cd \"$P\" || exit 1; if [ ! -f sdkconfig ]; then make defconfig || exit 1; fi; make -j4 %TARGET%"
if errorlevel 1 goto fail
echo [build] OK: %PROJ% (%TARGET%)
exit /b 0
:fail
echo [build] FAILED: %PROJ% (%TARGET%)
exit /b 1
