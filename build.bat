@echo off
setlocal
cd /d "%~dp0"
if not defined ZIG set "ZIG=zig"
if not exist build mkdir build
if not exist build exit /b 1
if not defined ZIG_GLOBAL_CACHE_DIR set "ZIG_GLOBAL_CACHE_DIR=%CD%\build\cache"
set "ZIG_LOCAL_CACHE_DIR=%ZIG_GLOBAL_CACHE_DIR%"
if not exist "%ZIG_GLOBAL_CACHE_DIR%" mkdir "%ZIG_GLOBAL_CACHE_DIR%"
pushd res
"%ZIG%" rc /fo ..\build\app.res app.rc
if errorlevel 1 (popd & exit /b 1)
popd
set "OPTS=-target x86_64-windows-gnu -std=c11 -Oz -s -municode -Wall -Wextra -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--subsystem,windows -luser32 -lgdi32 -lshell32 -lole32 -ladvapi32 -lcomdlg32 -luuid -lcomctl32 -lshcore"
"%ZIG%" cc src\main.c src\menu.c src\note.c src\shell.c src\store.c src\desktop.c src\settings.c build\app.res %OPTS% -o build\Listik.exe
if errorlevel 1 exit /b 1
echo Built build\Listik.exe
if /I not "%~1"=="test" exit /b 0
set "CHECK=build\test-%RANDOM%-%RANDOM%"
mkdir "%CHECK%" || exit /b 1
"%ZIG%" cc tests\integration.c build\app.res %OPTS% -o "%CHECK%\tests.exe"
if errorlevel 1 exit /b 1
cd /d "%CHECK%"
start "" /wait tests.exe
set "RESULT=%ERRORLEVEL%"
type report.txt
exit /b %RESULT%
