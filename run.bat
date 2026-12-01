@echo off
rem Builds Cellular Automata if needed, then starts it.
rem Needs g++ (MinGW-w64, e.g. from https://www.msys2.org) and SFML 2.6.
rem   run.bat            build if needed, then run
rem   run.bat rebuild    force a rebuild first
setlocal
cd /d "%~dp0"

if /i "%~1"=="rebuild" del /q cellular_automata.exe 2>nul
if exist cellular_automata.exe goto run

where g++ >nul 2>&1
if errorlevel 1 (
    echo g++ was not found.
    echo Install MSYS2 from https://www.msys2.org, then in its MINGW64 shell run:
    echo   pacman -S mingw-w64-x86_64-gcc
    echo and add C:\msys64\mingw64\bin to your PATH.
    pause
    exit /b 1
)

set SOURCES=src\App.cpp src\Grid.cpp src\Palette.cpp src\Platform.cpp src\Rules.cpp src\Storage.cpp src\Ui.cpp src\main.cpp
set LIBS=-lsfml-graphics -lsfml-window -lsfml-system -lgdi32

echo Building...
if defined SFML_DIR (
    g++ -std=c++17 -O2 -o cellular_automata.exe %SOURCES% -I"%SFML_DIR%\include" -L"%SFML_DIR%\lib" %LIBS%
) else (
    g++ -std=c++17 -O2 -o cellular_automata.exe %SOURCES% %LIBS%
)
if errorlevel 1 (
    echo.
    echo The build failed. This program needs SFML 2.6 ^(not 3.x^).
    echo Download "GCC MinGW 64-bit" SFML 2.6 from https://www.sfml-dev.org/download/sfml/2.6.2/
    echo unzip it, and point SFML_DIR at it before running this again, for example:
    echo   set SFML_DIR=C:\SFML-2.6.2
    echo Its bin folder must also be on your PATH so the program can find the SFML DLLs.
    pause
    exit /b 1
)

:run
start "" cellular_automata.exe
