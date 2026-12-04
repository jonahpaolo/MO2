@echo off
rem Builds csopesy.exe from the source in src\ (needs g++ with C++17, e.g. MSYS2 / MinGW-w64).
rem Double-click this file, or run "build.bat" from a terminal in this folder.

cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
    echo g++ was not found. Install MSYS2 / MinGW-w64 and add its bin folder
    echo ^(for example C:\msys64\ucrt64\bin^) to the PATH, then try again.
    pause
    exit /b 1
)

rem Collect every .cpp under src\ (Windows does not expand src\*\*.cpp for g++).
setlocal enabledelayedexpansion
set "FILES="
for /r "src" %%f in (*.cpp) do set FILES=!FILES! "%%f"

echo Building csopesy.exe ...
g++ -std=c++17 -O2 -Wall -Wextra -pthread -static -Isrc !FILES! -o csopesy.exe
if errorlevel 1 (
    echo.
    echo Build FAILED. See the errors above.
    echo If it says "Permission denied", close the running csopesy.exe first.
    pause
    exit /b 1
)

echo Build succeeded: csopesy.exe
pause
