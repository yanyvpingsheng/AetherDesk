@echo off
setlocal
cd /d "%~dp0..\.."
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set "tempdir=hot\build\Panel test %RANDOM%-%RANDOM%"
if exist "%tempdir%" exit /b 1
mkdir "%tempdir%" || exit /b 1
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /DNOMINMAX /DWIN32_LEAN_AND_MEAN hot\tests\PanelIO.cpp /Fo:"%tempdir%\PanelIO.obj" /Fe:"%tempdir%\PanelIO.exe"
if errorlevel 1 exit /b 1
"%tempdir%\PanelIO.exe"
exit /b %errorlevel%
