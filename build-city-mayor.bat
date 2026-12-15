@echo off
setlocal
rem Build City Mayor plugin (MSVC x64 or MinGW-w64). 
set ROOT=%~dp0
set SRC=%ROOT%src\city_mayor.cpp
set OUT=%ROOT%build
if not exist "%OUT%" mkdir "%OUT%"

where cl >nul 2>nul
if %errorlevel%==0 (
  echo [INFO] Building with MSVC...
  cl /nologo /LD /MT /O2 /EHsc /W3 /I"%ROOT%src" "%SRC%" /link /OUT:"%OUT%\city_mayor.dll"
  if errorlevel 1 (echo [ERROR] Build failed.& exit /b 1)
  goto ok
)

where x86_64-w64-mingw32-g++ >nul 2>nul
if %errorlevel%==0 (
  echo [INFO] Building with MinGW-w64...
  x86_64-w64-mingw32-g++ -shared -static -O2 -std=c++17 -I"%ROOT%src" "%SRC%" -o "%OUT%\city_mayor.dll" -s
  if errorlevel 1 (echo [ERROR] Build failed.& exit /b 1)
  goto ok
)

where g++ >nul 2>nul
if %errorlevel%==0 (
  echo [INFO] Building with g++...
  g++ -shared -static -O2 -std=c++17 -I"%ROOT%src" "%SRC%" -o "%OUT%\city_mayor.dll" -s
  if errorlevel 1 (echo [ERROR] Build failed.& exit /b 1)
  goto ok
)

echo [ERROR] No compiler found. Install VS Build Tools (x64 Native Tools) or MinGW-w64.
exit /b 1

:ok
echo [OK] Built %OUT%\city_mayor.dll
echo Copy to: ^<game^>\tesmioloader\plugins\city_mayor.dll
echo Copy config to: ^<game^>\tesmioloader\plugins\city_mayor.ini
echo Then add: city_mayor=1 to tesmioloader\tesmioloader.ini
