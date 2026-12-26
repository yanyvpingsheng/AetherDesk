@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
if "%~1"=="" exit /b 2
if not exist "%~1\." exit /b 2
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=/LIBPATH:"xr\x64\lib" openxr_loader.lib user32.lib dxgi.lib d3d11.lib d3dcompiler.lib windowsapp.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib dwmapi.lib ole32.lib version.lib
cl hot\tests\LiveUpdate.cpp DirectTouch.obj Hands.obj Capture.obj Stream.obj /Fo:"%~1\LiveUpdate.obj" /Fe:"%~1\LiveUpdate.exe"
if errorlevel 1 exit /b 1
if not "%~2"=="variant" exit /b 0
cl /c /DDESK_FEATURE_DLL /LD scene\Plugin.cpp /Fo:"%~1\Scene.obj"
if errorlevel 1 exit /b 1
cl /LD /DDESK_FEATURE_DLL hot\tests\Variant.cpp "%~1\Scene.obj" /Fo:"%~1\Variant.obj" /Fe:"%~1\Variant.dll" /link /INCREMENTAL:NO /Brepro
exit /b %errorlevel%
