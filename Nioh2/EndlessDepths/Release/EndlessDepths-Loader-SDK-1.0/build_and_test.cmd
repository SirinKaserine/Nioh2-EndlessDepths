@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not defined ZIG_EXE set "ZIG_EXE=zig.exe"
"%ZIG_EXE%" version
if errorlevel 1 goto failed
if not exist out mkdir out
if not exist out goto failed
set "FLAGS=-target x86_64-windows-gnu -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -fno-exceptions -fno-rtti"
"%ZIG_EXE%" c++ %FLAGS% -shared Source\loader.cpp -o out\dinput8-standalone.dll
if errorlevel 1 goto failed
"%ZIG_EXE%" c++ %FLAGS% -municode Source\loader_test.cpp -o out\loader_test.exe -ldxguid
if errorlevel 1 goto failed
"%ZIG_EXE%" c++ %FLAGS% Adapter\EndlessDepthsLoader.cpp Example\adapter_test.cpp -o out\adapter_test.exe
if errorlevel 1 goto failed
out\loader_test.exe "%CD%\out\dinput8-standalone.dll"
if errorlevel 1 goto failed
out\adapter_test.exe
if errorlevel 1 goto failed
echo PASS. Build products are under out\. No files installed.
popd
exit /b 0

:failed
echo Build or test failed. Check ZIG_EXE and the output above.
popd
exit /b 1
