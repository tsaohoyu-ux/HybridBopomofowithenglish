@echo off
cd /d "%~dp0"
where g++ >nul 2>nul
if %errorlevel% equ 0 (
    g++ -std=c++17 -O2 -mwindows EngineCore_win.cpp win_ime_main.cpp -lgdiplus -o HybridBopomofoWin.exe
    echo Build succeeded: HybridBopomofoWin.exe
    exit /b 0
)
where cl >nul 2>nul
if %errorlevel% equ 0 (
    cl /std:c++17 /EHsc /O2 EngineCore_win.cpp win_ime_main.cpp gdiplus.lib /link /SUBSYSTEM:WINDOWS /OUT:HybridBopomofoWin.exe
    echo Build succeeded: HybridBopomofoWin.exe
    exit /b 0
)
echo Neither g++ nor cl was found in PATH.
exit /b 1
