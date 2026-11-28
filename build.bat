@echo off
REM ---------------------------------------------------------------
REM  WiimoteAirMouse - local build (Visual Studio 2019/2022)
REM  Run this from a "x64 Native Tools Command Prompt for VS".
REM ---------------------------------------------------------------
setlocal

if not exist build mkdir build

echo [1/3] compiling resources...
rc /nologo /i res /fo build\app.res res\app.rc
if errorlevel 1 goto :fail

echo [2/3] compiling sources...
cl /nologo /EHsc /O2 /MT /W3 /DUNICODE /D_UNICODE /Fo:build\ /Fd:build\ ^
   src\main.cpp src\wiimote.cpp ^
   /Fe:build\WiimoteAirMouse.exe ^
   /link /SUBSYSTEM:WINDOWS build\app.res ^
   bthprops.lib hid.lib setupapi.lib user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib advapi32.lib
if errorlevel 1 goto :fail

echo [3/3] done
echo.
echo   build\WiimoteAirMouse.exe
exit /b 0

:fail
echo.
echo BUILD FAILED
exit /b 1
