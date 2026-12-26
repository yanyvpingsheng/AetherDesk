@echo off
call "%~dp0..\vc.cmd" >nul
cd /d "%~dp0"
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /MD /D_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING test.cpp /Fe:test.exe && test.exe
