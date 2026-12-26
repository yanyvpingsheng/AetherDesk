@echo off
setlocal
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG /W4 Test.cpp /Fe:Test.exe /link d3d11.lib dxgi.lib d3dcompiler.lib advapi32.lib
if errorlevel 1 exit /b 1
Test.exe
