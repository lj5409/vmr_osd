@echo off
setlocal
REM Build VMR-OSD v2.0.0 for Windows (Visual Studio cl.exe or MinGW-w64 gcc)

set SRCS=vmr_osd.c vmr_osd_core.c
set RES=build\vmr_osd.res
set OUT=build\vmr_osd.exe

if not exist build mkdir build

echo Checking for available compilers...

where cl >nul 2>&1
if not errorlevel 1 (
    echo Found Visual Studio cl.exe
    goto :vs_compile
)

where gcc >nul 2>&1
if not errorlevel 1 (
    echo Found MinGW gcc
    goto :mingw_compile
)

echo ERROR: No compiler found!
echo Please install Visual Studio (C++ Desktop workload) or MinGW-w64.
exit /b 1

:vs_compile
echo Compiling resources with rc.exe...
where rc >nul 2>&1
if errorlevel 1 (
    echo WARNING: rc.exe not found, building without embedded resources.
    set RES=
) else (
    rc /nologo /fo %RES% vmr_osd.rc
    if errorlevel 1 (
        echo ERROR: Resource compilation failed.
        exit /b 1
    )
)

echo Compiling %OUT% with MSVC...
cl /nologo /O2 /MT /W4 /D_CRT_SECURE_NO_DEPRECATE /DUNICODE /D_UNICODE ^
   %SRCS% %RES% ^
   user32.lib kernel32.lib shell32.lib gdi32.lib advapi32.lib ^
   /Fo:build\ /link /SUBSYSTEM:WINDOWS /OUT:%OUT%

if errorlevel 1 (
    echo Compilation failed.
    exit /b 1
)
echo Successfully built %OUT% with MSVC.
goto :end

:mingw_compile
echo Compiling resources with windres...
where windres >nul 2>&1
if errorlevel 1 (
    echo WARNING: windres not found, building without embedded resources.
    set RES=
) else (
    windres vmr_osd.rc -O coff -o %RES%
    if errorlevel 1 (
        echo ERROR: Resource compilation failed.
        exit /b 1
    )
)

echo Compiling %OUT% with MinGW-w64...
gcc -O2 -Wall -Wextra -mwindows -DUNICODE -D_UNICODE -D_CRT_SECURE_NO_DEPRECATE ^
    %SRCS% %RES% -o %OUT% ^
    -luser32 -lkernel32 -lshell32 -lgdi32 -ladvapi32 -lm

if errorlevel 1 (
    echo Compilation failed.
    exit /b 1
)
echo Successfully built %OUT% with MinGW-w64.

:end
echo Done! Output binary: %OUT%
endlocal
