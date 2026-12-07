@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
  echo ERROR: CMake was not found. Install CMake and Visual Studio 2022 with Desktop development with C++.
  pause
  exit /b 1
)

cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto failed

cmake --build build --config Release --target PAJAKORVA_EQ_VST3 --parallel
if errorlevel 1 goto failed

echo.
echo BUILD COMPLETE.
echo VST3 output should be in:
echo %CD%\build\PAJAKORVA_EQ_artefacts\Release\VST3\PAJAKORVA EQ.vst3
pause
exit /b 0

:failed
echo.
echo BUILD FAILED. Copy the full error output and send it back for fixing.
pause
exit /b 1
