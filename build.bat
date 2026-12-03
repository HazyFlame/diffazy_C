@echo off
rem Builds the FLTK static libraries (first run only) and then the application.
setlocal
set "HERE=%~dp0"

if exist "%HERE%third_party\fltk-build\lib\fltk.lib" (
    echo [1/2] FLTK already built, skipping.
) else (
    echo [1/2] Building FLTK static libraries, this takes a few minutes...
    call "%HERE%tools\build_fltk.bat"
    if errorlevel 1 (
        echo FLTK build failed.
        exit /b 1
    )
)

echo [2/2] Building diffazy.exe ...
call "%HERE%tools\build_app.bat"
if errorlevel 1 (
    echo Application build failed.
    exit /b 1
)

echo.
echo Done: %HERE%app\build\diffazy.exe
