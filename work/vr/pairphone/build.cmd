@echo off
setlocal
cd /d "%~dp0"
chcp 65001 >nul
set "CSC=%windir%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
set "ARGS=/nologo /optimize+ /platform:x64 /codepage:65001 /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll Phone.cs Window.cs Program.cs Qr.cs ..\AdbTools.cs"
"%CSC%" /target:winexe /win32icon:..\..\..\art\AetherDesk.ico /out:AetherPhone.exe %ARGS% || exit /b 1
"%CSC%" /target:exe /define:PREVIEW /out:Preview.exe %ARGS% || exit /b 1
Preview.exe
