@echo off
setlocal
if /i "%~1"=="hot" goto hot
call "%~dp0vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=/LIBPATH:"xr\x64\lib" openxr_loader.lib user32.lib dxgi.lib d3d11.lib d3dcompiler.lib windowsapp.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib version.lib
copy /y xr\x64\bin\openxr_loader.dll . >nul
if "%1"=="probe" (cl Probe.cpp /Fe:Probe.exe && exit /b 0) else if "%1"=="layout" (cl TestLayout.cpp /Fe:TestLayout.exe && exit /b 0) else (
  rc /nologo icon.rc
  cl /MP Desk.cpp Capture.cpp DirectTouch.cpp Stream.cpp Hands.cpp mobile\Mobile.cpp icon.res /Fe:Desk.exe /link /SUBSYSTEM:WINDOWS && exit /b 0
)
exit /b 1
:hot
pwsh.exe -NoProfile -NonInteractive -File "%~dp0hot\Update.ps1"
exit /b %errorlevel%

