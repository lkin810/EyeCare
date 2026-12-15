@echo off
REM ============================================================
REM  EyeCare v8.4 - MSVC 构建（纯护眼提醒版）
REM  自动定位 VS 2022，双击即可编译
REM ============================================================
setlocal
cd /d "%~dp0"

echo ============================================
echo   EyeCare v8.4 (纯护眼提醒版) - MSVC 构建
echo ============================================

REM 1. 检查 cl 是否已在 PATH
where cl >nul 2>&1
if %ERRORLEVEL%==0 goto COMPILE

REM 2. 用 vswhere 定位 VS
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto NOVS
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto NOVS
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
goto COMPILE

:NOVS
echo 错误: 未找到 Visual Studio 2022 Build Tools
echo 请在 "x64 Native Tools Command Prompt for VS 2022" 中运行本脚本
exit /b 1

:COMPILE
echo [1/2] 编译资源...
rc /nologo EyeCare.rc
if errorlevel 1 goto FAIL

echo [2/2] 编译并链接 9 个模块...
set SRC=src\ec_config.cpp src\ec_core.cpp src\ec_notify.cpp src\ec_render.cpp src\ec_ui_main.cpp src\ec_ui_break.cpp src\ec_ui_float.cpp src\ec_ui_stats.cpp src\ec_app.cpp
cl /nologo /O2 /std:c++17 /utf-8 /EHsc /W4 /Iinclude %SRC% EyeCare.res ^
   /link /SUBSYSTEM:WINDOWS gdiplus.lib ole32.lib shell32.lib comctl32.lib winmm.lib advapi32.lib shfolder.lib wtsapi32.lib dwmapi.lib ^
   /OUT:EyeCare.exe
if errorlevel 1 goto FAIL

echo.
echo ============================================
echo   构建成功: EyeCare.exe
echo ============================================
del /q EyeCare.res >nul 2>&1
exit /b 0

:FAIL
echo 构建失败
exit /b 1
