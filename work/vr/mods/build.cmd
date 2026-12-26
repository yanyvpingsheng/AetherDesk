@echo off
setlocal
cd /d "%~dp0"
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
if not exist build mkdir build
set CL=/nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG /LD
cl "%~1.cpp" /Fo:"build\%~1.obj" /Fe:"build\%~1.dll" /link /INCREMENTAL:NO /Brepro
exit /b %errorlevel%
