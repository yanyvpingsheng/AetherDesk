@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /I"..\..\xr\include" Showcase.cpp /Fe:Showcase.exe /link user32.lib gdiplus.lib d3d11.lib d3dcompiler.lib ole32.lib
if errorlevel 1 exit /b 1
Showcase.exe %1
exit /b %errorlevel%
