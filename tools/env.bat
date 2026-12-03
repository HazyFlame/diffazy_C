@echo off
rem ---------------------------------------------------------------
rem  Shared MSVC x64 environment.
rem  ROOT is derived from this file's location, so the project can be
rem  cloned anywhere. vcvars64.bat cannot detect the Windows SDK here
rem  because reg.exe is blocked by policy, so the SDK paths are set
rem  explicitly.
rem ---------------------------------------------------------------
for %%i in ("%~dp0..") do set "ROOT=%%~fi"
set "SDKROOT=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"

rem --- locate vcvars64.bat (VS 2022 first, then any newer VS install)
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" set "VCVARS="
if not defined VCVARS (
    for %%v in (18 17) do (
        if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\%%v\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\%%v\Community\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if defined VCVARS call "%VCVARS%" >nul 2>&1

rem --- locate cmake (bundled copy in tools\ first, then the one shipped with VS)
set "CMAKEDIR=%ROOT%\tools\cmake-3.31.6-windows-x86_64\bin"
if not exist "%CMAKEDIR%\cmake.exe" set "CMAKEDIR="
if not defined CMAKEDIR (
    for %%v in (18 17) do (
        if not defined CMAKEDIR if exist "C:\Program Files\Microsoft Visual Studio\%%v\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "CMAKEDIR=C:\Program Files\Microsoft Visual Studio\%%v\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    )
)
if defined CMAKEDIR set "PATH=%CMAKEDIR%;%PATH%"

set "WindowsSdkDir=%SDKROOT%\"
set "WindowsSDKVersion=%SDKVER%\"
set "PATH=%SDKROOT%\bin\%SDKVER%\x64;%PATH%"
set "INCLUDE=%SDKROOT%\Include\%SDKVER%\ucrt;%SDKROOT%\Include\%SDKVER%\shared;%SDKROOT%\Include\%SDKVER%\um;%INCLUDE%"
set "LIB=%SDKROOT%\Lib\%SDKVER%\ucrt\x64;%SDKROOT%\Lib\%SDKVER%\um\x64;%LIB%"
