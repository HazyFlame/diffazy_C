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

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set "WindowsSdkDir=%SDKROOT%\"
set "WindowsSDKVersion=%SDKVER%\"
set "PATH=%SDKROOT%\bin\%SDKVER%\x64;%ROOT%\tools\cmake-3.31.6-windows-x86_64\bin;%PATH%"
set "INCLUDE=%SDKROOT%\Include\%SDKVER%\ucrt;%SDKROOT%\Include\%SDKVER%\shared;%SDKROOT%\Include\%SDKVER%\um;%INCLUDE%"
set "LIB=%SDKROOT%\Lib\%SDKVER%\ucrt\x64;%SDKROOT%\Lib\%SDKVER%\um\x64;%LIB%"
