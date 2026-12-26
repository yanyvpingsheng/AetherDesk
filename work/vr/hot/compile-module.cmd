@echo off
setlocal
cd /d "%~dp0.."
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /I"hot" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG /DDESK_FEATURE_DLL /LD
set LINK=user32.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib ole32.lib version.lib d3d11.lib d3dcompiler.lib
if not exist hot\build mkdir hot\build
cl /c scene\Plugin.cpp /Fo:hot\build\Scene.obj
if errorlevel 1 exit /b 1
if /i "%~1"=="test" (
   cl hot\tests\Variant.cpp hot\build\Scene.obj /Fo:hot\build\Variant.obj /Fe:hot\build\Variant.dll /link /INCREMENTAL:NO /Brepro
) else (
   cl hot\Feature.cpp hot\build\Scene.obj /Fo:hot\build\Feature.obj /Fe:hot\build\Feature.dll /link /INCREMENTAL:NO /Brepro
)
exit /b %errorlevel%
