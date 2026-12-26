@echo off
setlocal
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG /W4 Test.cpp /Fe:SnapTest.exe /link gdiplus.lib d3d11.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
SnapTest.exe

