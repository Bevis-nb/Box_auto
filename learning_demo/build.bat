@echo off
rem ============================================================
rem  build.bat - 一键编译靶场 + 追踪学习 demo
rem  支持两种工具链（自动检测）：
rem    1) MSVC (cl.exe)   —— 在 "x64 Native Tools Command Prompt" 中运行
rem    2) MinGW (g++)     —— 任何命令行中运行
rem ============================================================
setlocal

where cl >nul 2>nul
if %errorlevel%==0 goto :msvc

where g++ >nul 2>nul
if %errorlevel%==0 goto :mingw

echo [ERROR] Neither MSVC (cl.exe) nor MinGW (g++) found in PATH.
exit /b 1

:msvc
echo === Building with MSVC ===
cl /nologo /std:c++17 /O2 /EHsc target_range.cpp /Fe:target_range.exe user32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS
cl /nologo /std:c++17 /O2 /EHsc auto_aim_demo.cpp /Fe:auto_aim_demo.exe user32.lib gdi32.lib
goto :done

:mingw
echo === Building with MinGW ===
g++ -std=c++17 -O2 target_range.cpp -o target_range.exe -mwindows -lgdi32 -luser32
g++ -std=c++17 -O2 auto_aim_demo.cpp -o auto_aim_demo.exe -lgdi32 -luser32
goto :done

:done
echo.
echo Build finished: target_range.exe / auto_aim_demo.exe
endlocal
