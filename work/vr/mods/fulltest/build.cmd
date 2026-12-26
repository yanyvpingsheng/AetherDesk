@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"..\..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=/LIBPATH:"..\..\xr\x64\lib" openxr_loader.lib user32.lib dxgi.lib d3d11.lib d3dcompiler.lib windowsapp.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib version.lib
cl Full.cpp ..\..\DirectTouch.obj ..\..\Hands.obj ..\..\Capture.obj ..\..\Stream.obj /Fe:Full.exe
if errorlevel 1 exit /b 1
Full.exe
exit /b %errorlevel%
