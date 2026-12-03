@echo off
call "%~dp0env.bat"
cd /d "%ROOT%\app"
if not exist build mkdir build
pushd build
cl /nologo /std:c++17 /EHsc /O2 /MD /W3 /I..\src ^
   ..\tests\test_engine.cpp ..\src\json.cpp ..\src\xml.cpp ..\src\util.cpp ^
   ..\src\normalize.cpp ..\src\diff.cpp ..\src\structdiff.cpp ^
   /Fe:test_engine.exe
if errorlevel 1 (popd & echo TESTBUILD_FAILED & exit /b 1)
popd
"%ROOT%\app\build\test_engine.exe"
