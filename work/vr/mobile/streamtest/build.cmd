@echo off
setlocal
cd /d "%~dp0"
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set "CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /W4"
cl /c ..\Mobile.cpp /Fo:Mobile.obj
if errorlevel 1 exit /b 1
if not exist check.cpp exit /b 0
cl check.cpp /Fe:check.exe
if errorlevel 1 exit /b 1
.\check.exe
