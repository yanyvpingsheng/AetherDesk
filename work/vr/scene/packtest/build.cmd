@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"..\..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN Generate.cpp /Fe:Generate.exe /link ole32.lib gdiplus.lib windowscodecs.lib && Generate.exe
