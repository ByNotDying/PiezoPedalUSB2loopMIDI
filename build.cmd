@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>&1
if errorlevel 1 (
  echo Run this from an x64 Native Tools Command Prompt for Visual Studio.
  echo Install the Desktop development with C++ workload and Windows 10/11 SDK.
  exit /b 1
)
cl /nologo /std:c++20 /EHsc /O2 /W4 /DUNICODE /D_UNICODE main.cpp /Fe:ku100-midi.exe /link ole32.lib winmm.lib avrt.lib uuid.lib
if errorlevel 1 exit /b 1
echo Built ku100-midi.exe
