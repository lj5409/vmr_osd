@echo off
REM Compile vmr_osd for Windows using available compiler
REM This script tries to use Visual Studio cl.exe first, then falls back to MinGW gcc

set SRC=vmr_osd.c
set RES=vmr_osd.res
set OUT=vmr_osd.exe

echo Checking for available compilers...

REM Check for Visual Studio cl.exe
where cl >nul 2>&1
if not errorlevel 1 (
    echo Found Visual Studio cl.exe
    goto :vs_compile
)

REM Check for MinGW gcc
where gcc >nul 2>&1
if not errorlevel 1 (
    echo Found MinGW gcc
    goto :mingw_compile
)

echo ERROR: No compiler found!
echo Please install either:
echo 1. Visual Studio with C++ development tools
echo 2. MinGW-w64 (gcc compiler for Windows)
echo Then run this script again.
pause
exit /b 1

:vs_compile
echo Compiling with Visual Studio cl.exe...

REM Check for rc.exe (resource compiler)
where rc >nul 2>&1
if errorlevel 1 (
    echo WARNING: rc.exe not found, using existing .res file if available.
) else (
    echo Compiling resources...
    rc /fo %RES% vmr_osd.rc
    if errorlevel 1 (
        echo Resource compilation failed, using existing .res file if available.
    )
)

echo Compiling main program...
cl /nologo /O2 /MT /W3 /D_CRT_SECURE_NO_DEPRECATE /DUNICODE /D_UNICODE %SRC% %RES% user32.lib kernel32.lib shell32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS /OUT:%OUT%

if errorlevel 1 (
    echo Compilation failed.
    pause
    exit /b 1
)

echo Successfully compiled %OUT% with Visual Studio.
goto :end

:mingw_compile
echo Compiling with MinGW gcc...

REM Check if .res file exists, if not try to compile it
if exist %RES% (
    echo Using existing resource file %RES%
) else (
    echo Checking for windres (MinGW resource compiler)...
    where windres >nul 2>&1
    if not errorlevel 1 (
        echo Compiling resources with windres...
        windres vmr_osd.rc -O coff -o %RES%
        if errorlevel 1 (
            echo Resource compilation failed, continuing without resources...
            set RES=
        )
    ) else (
        echo WARNING: windres not found, compiling without resources...
        set RES=
    )
)

echo Compiling main program...
gcc -O2 -mwindows -DUNICODE -D_UNICODE -D_CRT_SECURE_NO_DEPRECATE %SRC% %RES% -o %OUT% -luser32 -lkernel32 -lshell32 -lgdi32

if errorlevel 1 (
    echo Compilation failed.
    pause
    exit /b 1
)

echo Successfully compiled %OUT% with MinGW gcc.

:end
echo.
echo Done! You can run %OUT% to test the program.
pause