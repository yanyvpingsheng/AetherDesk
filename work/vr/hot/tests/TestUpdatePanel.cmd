@echo off
setlocal
call "%~dp0..\..\vc.cmd" >nul
if errorlevel 1 exit /b 1
set "OUT=%~dp0..\..\..\..\cache\UpdatePreview"
for %%L in (zh en) do if not exist "%OUT%\%%L" mkdir "%OUT%\%%L" || exit /b 1
cd /d "%OUT%" || exit /b 1
set CL=/nologo /EHsc /O1 /std:c++17 /utf-8 /MD /I"%~dp0..\..\xr\include" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG
set LINK=user32.lib shell32.lib advapi32.lib gdi32.lib gdiplus.lib ole32.lib
cl "%~dp0UpdatePanel.cpp" /Fe:UpdatePanel.exe || exit /b 1
for %%L in (zh en) do (
    cd /d "%OUT%\%%L" || exit /b 1
    set AETHERDESK_LANG=%%L
    ..\UpdatePanel.exe || exit /b 1
)
