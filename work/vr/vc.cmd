@echo off
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 0
set "AD_VS="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "AD_VS=%%i"
if not defined AD_VS (
 echo Install Visual Studio with the Desktop development with C++ workload. 1>&2
 exit /b 2
)
call "%AD_VS%\VC\Auxiliary\Build\vcvars64.bat"
exit /b %errorlevel%
