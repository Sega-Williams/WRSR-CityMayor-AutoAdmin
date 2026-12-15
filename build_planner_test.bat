@echo off
setlocal
cd /d %~dp0
set GPP=
where x86_64-w64-mingw32-g++ >nul 2>nul && set GPP=x86_64-w64-mingw32-g++
if "%GPP%"=="" where g++ >nul 2>nul && set GPP=g++
if "%GPP%"=="" (
  echo [SKIP] No g++ found. Planner unit test requires MinGW-w64/g++.
  exit /b 0
)
echo [INFO] Building planner unit test...
%GPP% -std=c++17 -O2 -I"%~dp0src" "%~dp0tests\test_planner.cpp" -o "%~dp0tests\test_planner.exe"
if errorlevel 1 exit /b 1
"%~dp0tests\test_planner.exe"
