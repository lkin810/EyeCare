@echo off
REM ============================================================
REM  EyeCare v8.4 -> GitHub 一键发布脚本
REM  用法：双击运行，或在命令行执行 publish.bat
REM
REM  脚本会依次：
REM    1. 检查 gh 登录状态（未登录则引导授权）
REM    2. 编译验证（有 MinGW 时）
REM    3. 提交并推送到 origin/main
REM ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"

set "REPO=https://github.com/lkin810/EyeCare.git"

echo ============================================
echo   EyeCare v8.4 发布脚本
echo ============================================
echo.

REM ---------- 1. 检查 gh ----------
where gh >nul 2>&1
if errorlevel 1 (
    echo [错误] 未找到 gh（GitHub CLI）
    echo        winget install --id GitHub.cli -e
    goto :end
)

gh auth status >nul 2>&1
if errorlevel 1 (
    echo [步骤 1/3] 需要登录 GitHub，浏览器将自动打开...
    echo          如果浏览器没开，请访问 https://github.com/login/device
    echo.
    gh auth login --hostname github.com --git-protocol https --web --skip-ssh-key
    if errorlevel 1 (
        echo [错误] 登录失败，请重试
        goto :end
    )
    echo.
    echo [步骤 1/3] 登录成功！
) else (
    echo [步骤 1/3] gh 登录状态正常
)
echo.

REM ---------- 2. 编译验证 ----------
set "CC_DIR=%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT.LLVM_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin"
if exist "%CC_DIR%\g++.exe" (
    echo [步骤 2/3] 正在编译验证...
    if not exist "build_verify" mkdir build_verify
    "%CC_DIR%\windres.exe" EyeCare.rc -O coff -o build_verify\EyeCare.res.o >nul 2>&1
    "%CC_DIR%\g++.exe" -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
        -municode -mwindows -static -Iinclude -I. src\*.cpp build_verify\EyeCare.res.o ^
        -o build_verify\EyeCare.exe ^
        -lgdiplus -lole32 -lshell32 -lcomctl32 -lwinmm -ladvapi32 -lshfolder -lwtsapi32 -ldwmapi
    if errorlevel 1 (
        echo [错误] 编译失败，请检查输出
        goto :end
    )
    echo         编译通过，产物：build_verify\EyeCare.exe
) else (
    echo [步骤 2/3] 未找到 MinGW，跳过编译验证
)
echo.

REM ---------- 3. 提交并推送 ----------
echo [步骤 3/3] 提交并推送...
git add -A
git commit -q -m "v8.4: Night Mist UI refresh" 2>nul
if errorlevel 1 (
    echo         没有需要提交的变更
) else (
    echo         已提交
)

git push origin main
if errorlevel 1 (
    echo [错误] 推送失败，请检查网络/代理
    goto :end
)

echo.
echo ============================================
echo   发布成功！
echo   https://github.com/lkin810/EyeCare
echo ============================================

:end
echo.
pause
