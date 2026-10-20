@echo off
rem One-command build for Windows. Usage: build.bat [run]
setlocal
set PATH=%APPDATA%\Python\Python312\Scripts;C:\mingw64\bin;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc || exit /b 1
cmake --build build || exit /b 1
if /i "%1"=="run" start "" build\MultiverseRevival.exe
