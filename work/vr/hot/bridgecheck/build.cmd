@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /I"..\..\xr\include" /I"..\.."
set LINK=user32.lib gdiplus.lib gdi32.lib ole32.lib shell32.lib
cl /LD /DDESK_FEATURE_DLL Feature.cpp /Fe:BridgeProbe.dll
if errorlevel 1 exit /b 1
cl Host.cpp ..\..\DirectTouch.cpp /Fe:BridgeCheck.exe
if errorlevel 1 exit /b 1
BridgeCheck.exe
exit /b %errorlevel%
