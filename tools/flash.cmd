@echo off
rem Flash an ESP8266_RTOS_SDK project over the CP210x/CH340 serial port.
rem Usage: flash.cmd [project_dir] [COM port, default COM4]
setlocal
set "PROJ=%~1"
if "%PROJ%"=="" set "PROJ=D:\ESP8266\projects\meteostation"
set "PORT=%~2"
if "%PORT%"=="" set "PORT=COM4"
set "MSYSTEM=MINGW32"
set "BATCH_BUILD=1"
"D:\ESP8266\msys64\usr\bin\bash.exe" -lc "source /d/ESP8266/tools/env.sh; P=$(cygpath -u '%PROJ%'); cd \"$P\" || exit 1; if [ ! -f sdkconfig ]; then make defconfig || exit 1; fi; make flash ESPPORT=%PORT%"
if errorlevel 1 goto fail
echo [flash] DONE: %PROJ% on %PORT%
exit /b 0
:fail
echo [flash] FAILED: %PROJ% on %PORT% (check wiring / hold FLASH+RST if download mode fails)
exit /b 1
