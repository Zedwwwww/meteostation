@echo off
rem Open serial monitor on the ESP8266 board.
rem Default baud 74880 = this SDK's default console baud (CONFIG_ESP_CONSOLE_UART_BAUDRATE=74880).
rem Usage: monitor.cmd [COM port] [baud]
setlocal
set "PORT=%~1"
if "%PORT%"=="" set "PORT=COM4"
set "BAUD=%~2"
if "%BAUD%"=="" set "BAUD=74880"
"C:\Users\Zed\.workbuddy\binaries\python\versions\3.13.12\python.exe" "D:\ESP8266\tools\serial_monitor.py" --port %PORT% --baud %BAUD%
