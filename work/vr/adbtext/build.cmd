@echo off
setlocal EnableExtensions DisableDelayedExpansion
if "%~1"=="" goto usage
if "%~2"=="" goto usage
for %%J in (javac.exe) do set "JDK=%%~dp$PATH:J"
if not exist "%JDK%\javac.exe" set "JDK=%JAVA_HOME%\bin"
if not exist "%JDK%\javac.exe" exit /b 2
pushd "%~dp0" || exit /b 2
set "BUILD=build-%RANDOM%-%RANDOM%"
mkdir "%BUILD%\classes" || goto failure
"%JDK%\javac.exe" -proc:none -g:none -encoding UTF-8 --release 8 -classpath android.jar -d "%BUILD%\classes" "%~1" || goto failure
"%JDK%\jar.exe" --create --file "%BUILD%\classes.jar" -C "%BUILD%\classes" . || goto failure
"%JDK%\java.exe" -cp r8.jar com.android.tools.r8.D8 --release --lib android.jar --min-api 26 --output "%BUILD%\dex.jar" "%BUILD%\classes.jar" || goto failure
"%JDK%\jar.exe" tf "%BUILD%\dex.jar" | "%SystemRoot%\System32\findstr.exe" /X /L "classes.dex" >nul || goto failure
copy /b /y "%BUILD%\dex.jar" "%~2" >nul || goto failure
echo Built %~nx2
popd
exit /b 0
:failure
popd
exit /b 1
:usage
echo Usage: build.cmd Source.java output.jar
exit /b 2
