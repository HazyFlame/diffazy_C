@echo off
call "%~dp0env.bat"
cmake -S "%ROOT%\third_party\fltk-1.4.5" -B "%ROOT%\third_party\fltk-build" -G "NMake Makefiles" ^
 -DCMAKE_BUILD_TYPE=Release ^
 -DFLTK_BUILD_SHARED_LIBS=OFF ^
 -DFLTK_BUILD_TEST=OFF ^
 -DFLTK_BUILD_EXAMPLES=OFF ^
 -DFLTK_BUILD_FLUID=OFF ^
 -DFLTK_BUILD_GL=OFF ^
 -DFLTK_BUILD_FORMS=OFF
if errorlevel 1 (echo CONFIGURE FAILED & exit /b 1)
cmake --build "%ROOT%\third_party\fltk-build" --parallel 8
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo FLTK_OK
