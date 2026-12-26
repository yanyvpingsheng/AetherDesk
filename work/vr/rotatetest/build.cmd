@echo off
setlocal
call "%~dp0..\vc.cmd" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DNOMINMAX /W4 /I"..\xr\include" Test.cpp /Fe:RotateTest.exe
if errorlevel 1 exit /b 1
RotateTest.exe
exit /b %errorlevel%
