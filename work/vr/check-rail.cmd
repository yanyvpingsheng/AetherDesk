@echo off
setlocal
call "%~dp0vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=/LIBPATH:"xr\x64\lib" openxr_loader.lib user32.lib dxgi.lib d3d11.lib d3dcompiler.lib windowsapp.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib version.lib
copy /y xr\x64\bin\openxr_loader.dll . >nul
if "%1"=="probe" (cl Probe.cpp /Fe:Probe.exe && exit /b 0) else if "%1"=="layout" (cl RailPreview.cpp DirectTouch.obj Hands.obj /Fe:RailPreview.exe && exit /b 0) else (
  rc /nologo icon.rc
  cl /MP Desk.cpp Capture.cpp AndroidPanel.cpp Hands.cpp icon.res /Fe:Desk.exe /link /SUBSYSTEM:WINDOWS /DELAYLOAD:openxr_loader.dll delayimp.lib && exit /b 0
)
exit /b 1





