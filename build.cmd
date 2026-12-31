@echo off
rem Builds play\MotorToon.exe from your own disc image:   build.cmd "D:\path\Motor Toon Grand Prix (USA).bin"
rem Needs Python 3, CMake, Ninja, clang, and the SDL3 development files in ext\sdl3.
setlocal
cd /d "%~dp0"
if "%~1"=="" if not exist work\exe\main.exe ( echo Usage: build.cmd "path to the .bin file" & exit /b 1 )
if not "%~1"=="" python -I tools\extract.py "%~1" work\exe || exit /b 1
python -I tools\recomp.py work\exe all gen || exit /b 1
cmake -G Ninja -B build -DCMAKE_C_COMPILER=clang || exit /b 1
cmake --build build || exit /b 1
echo OK: play\MotorToon.exe
