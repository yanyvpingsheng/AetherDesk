@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /I"xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
if not exist hot\build mkdir hot\build
cl hot\UpdateABI.cpp /Fo:hot\build\UpdateABI.obj /Fe:hot\build\UpdateABI.exe
if errorlevel 1 exit /b 1
hot\build\UpdateABI.exe
exit /b %errorlevel%
