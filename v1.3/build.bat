@echo off
rem Builds 32-bit community.dll (CSTORM.EXE is 32-bit) with a portable llvm-mingw toolchain kept
rem inside this folder (toolchain\llvm-mingw) - nothing to install. It is downloaded on first run.
rem Usage: build.bat ["path\to\game folder"]   (or set GAME) - installs dist\ and launches the game
setlocal enabledelayedexpansion
cd /d "%~dp0"

rem ANSI colors (Windows 10+ console): grab an ESC character
for /f %%e in ('echo prompt $E ^| cmd') do set "ESC=%%e"
echo.
echo   %ESC%[95m+================================================================+%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[0m                                                                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[96m   ####   ###   #   #  #   #  #   #  #   #  ###  #####  #   #%ESC%[0m   %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[96m  #      #   #  ## ##  ## ##  #   #  ##  #   #     #     # #%ESC%[0m    %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[96m  #      #   #  # # #  # # #  #   #  # # #   #     #      #%ESC%[0m     %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[36m  #      #   #  #   #  #   #  #   #  #  ##   #     #      #%ESC%[0m     %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[36m   ####   ###   #   #  #   #   ###   #   #  ###    #      #%ESC%[0m     %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[0m                                                                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[93m               ####    ###   #####   ####  #   #%ESC%[0m                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[93m               #   #  #   #    #    #      #   #%ESC%[0m                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[93m               ####   #####    #    #      #####%ESC%[0m                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[33m               #      #   #    #    #      #   #%ESC%[0m                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[33m               #      #   #    #     ####  #   #%ESC%[0m                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[0m                                                                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m        %ESC%[92mV1.3 Community Patch%ESC%[0m%ESC%[90m - community.dll build ^(x86^)%ESC%[0m        %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m^|%ESC%[0m%ESC%[0m                                                                %ESC%[95m^|%ESC%[0m
echo   %ESC%[95m+================================================================+%ESC%[0m
echo.

set LLVM_VER=20260922
set TC=%~dp0toolchain\llvm-mingw
if not exist "%TC%\bin\i686-w64-mingw32-clang.exe" (
    echo Downloading llvm-mingw %LLVM_VER% ^(~170 MB, one time^) into toolchain\ ...
    if not exist toolchain mkdir toolchain
    curl -L --fail -o toolchain\llvm-mingw.zip https://github.com/mstorsjo/llvm-mingw/releases/download/%LLVM_VER%/llvm-mingw-%LLVM_VER%-msvcrt-i686.zip || exit /b 1
    tar -xf toolchain\llvm-mingw.zip -C toolchain || exit /b 1
    move /y toolchain\llvm-mingw-%LLVM_VER%-msvcrt-i686 toolchain\llvm-mingw >nul || exit /b 1
    del toolchain\llvm-mingw.zip
    rem We only target x86: drop the other architectures (~230 MB)
    for %%a in (aarch64 armv7 x86_64) do rmdir /s /q "%TC%\%%a-w64-mingw32"
    for %%a in (aarch64 armv7 arm64ec x86_64) do del /q "%TC%\bin\%%a-w64-mingw32*" 2>nul
    del /q "%TC%\bin\i686-w64-mingw32uwp*" 2>nul)
set "PATH=%TC%\bin;%PATH%"

rem Compile + link via the Makefile, one job per CPU. Always a full rebuild: obj\ is cleared first and removed after.
mingw32-make clean
mingw32-make --no-print-directory -j%NUMBER_OF_PROCESSORS% || exit /b 1
mingw32-make clean
del /q dist\community.lib dist\community.exp dist\community.dll.a 2>nul

llvm-objdump -p dist\community.dll | findstr CommunityVersion

rem Set NOINSTALL=1 to build only (no copy to the game folder, no launch)
if defined NOINSTALL (echo Built dist\community.dll ^(NOINSTALL set: not installed^) & exit /b 0)

rem Game folder: first argument, else the GAME environment variable, else the default below.
if not "%~1"=="" set "GAME=%~1"
if not defined GAME set "GAME=C:\GOG Games\Missionforce Cyberstorm"
tasklist /fi "imagename eq CSTORM.EXE" | "%SystemRoot%\System32\find.exe" /i "CSTORM.EXE" >nul && (echo CSTORM.EXE is running - close it first & pause & exit /b 1)
xcopy /e /i /y /q dist "%GAME%" >nul || (echo Copy to "%GAME%" failed & pause & exit /b 1)
start "" /d "%GAME%" "%GAME%\CSTORM.EXE"

pause
