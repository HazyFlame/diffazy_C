@echo off
setlocal
call "%~dp0env.bat"
cd /d "%ROOT%\app"
if not exist build mkdir build

rem --- icon + version resources (also gives the window its icon)
rc /nologo /fo build\diffazy.res resources\diffazy.rc
if errorlevel 1 (echo RESOURCE_FAILED & exit /b 1)

cl /nologo /std:c++17 /utf-8 /EHsc /O2 /MD /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX ^
   /I"%ROOT%\app\src" /I"%ROOT%\app\resources" ^
   /I"%ROOT%\third_party\fltk-1.4.5" /I"%ROOT%\third_party\fltk-build" ^
   src\main.cpp src\json.cpp src\xml.cpp src\util.cpp src\normalize.cpp ^
   src\diff.cpp src\structdiff.cpp src\theme.cpp src\widgets.cpp src\panels.cpp ^
   /Fo:build\ /Fe:build\diffazy.exe ^
   /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /LIBPATH:"%ROOT%\third_party\fltk-build\lib" ^
   build\diffazy.res ^
   fltk_images.lib fltk_png.lib fltk_z.lib fltk.lib ^
   ws2_32.lib comctl32.lib gdi32.lib user32.lib shell32.lib ole32.lib ^
   uuid.lib comdlg32.lib oleacc.lib winspool.lib advapi32.lib gdiplus.lib dwmapi.lib
if errorlevel 1 (echo APP_BUILD_FAILED & exit /b 1)
echo APP_OK
