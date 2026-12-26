@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"..\..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=user32.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib ole32.lib
cl test.cpp /Fe:test.exe && test.exe || exit /b 1
cl /DDESK_FEATURE_DLL /c ..\..\hot\Feature.cpp /Fo:menu-module.obj
