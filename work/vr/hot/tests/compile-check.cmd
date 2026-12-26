@echo off
setlocal
cd /d "%~dp0..\.."
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=/LIBPATH:"xr\x64\lib" openxr_loader.lib user32.lib dxgi.lib d3d11.lib d3dcompiler.lib windowsapp.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib version.lib
if not exist hot\build mkdir hot\build
cl hot\tests\Flow.cpp DirectTouch.obj Hands.obj Capture.obj Stream.obj /Fo:hot\build\Flow.obj /Fe:hot\build\Flow.exe
exit /b %errorlevel%
