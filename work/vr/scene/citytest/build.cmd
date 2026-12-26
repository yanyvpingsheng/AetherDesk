@echo off
setlocal
cd /d "%~dp0"
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"..\..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /W4 check.cpp /Fe:check.exe
if errorlevel 1 exit /b 1
.\check.exe
