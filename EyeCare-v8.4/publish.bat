@echo off
REM ============================================================
REM  EyeCare v8.4 -> GitHub 一键发布脚本
REM  用法：双击运行，或在命令行执行 publish.bat
REM
REM  脚本会依次：
REM    1. 检查 gh 登录状态（未登录则引导授权）
REM    2. 编译验证（环境中有 g++ 时）
REM    3. 提交并推送到 origin/main
REM
REM  仓库地址取自当前目录的 git remote origin，不写死任何账号。
REM ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"

echo ============================================
echo   EyeCare v8.4 发布脚本
echo ============================================
echo.

REM ---------- 0. 读取远程仓库地址 ----------
for /f "delims=" %%i in ('git remote get-url origin 2^>nul') do set "REPO=%%i"
if not defined REPO (
    echo [错误] 当前目录不是 git 仓库，或没有配置 origin
    echo        请先执行：
    echo            git init -b main
    echo            git remote add origin ^<你的仓库地址^>
    goto :end
)
echo 目标仓库：!REPO!
echo.

REM ---------- 1. 检查 gh ----------
where gh >nul 2>&1
if errorlevel 1 (
    echo [警告] 未找到 gh（GitHub CLI），将跳过登录检查
    echo        winget install --id GitHub.cli -e
    goto :build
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

:build
REM ---------- 2. 编译验证 ----------
where g++ >nul 2>&1
if errorlevel 1 (
    echo [步骤 2/3] 未找到 g++，跳过编译验证
    goto :commit
)

echo [步骤 2/3] 正在编译验证...
if not exist "build_verify" mkdir build_verify
where windres >nul 2>&1
if not errorlevel 1 (
    windres EyeCare.rc -O coff -o build_verify\EyeCare.res.o >nul 2>&1
    set "RES=build_verify\EyeCare.res.o"
) else (
    set "RES="
)
g++ -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
    -municode -mwindows -static -Iinclude -I. src\*.cpp !RES! ^
    -o build_verify\EyeCare.exe ^
    -lgdiplus -lole32 -lshell32 -lcomctl32 -lwinmm -ladvapi32 -lshfolder -lwtsapi32 -ldwmapi
if errorlevel 1 (
    echo [错误] 编译失败，请检查输出
    goto :end
)
echo         编译通过，产物：build_verify\EyeCare.exe
echo.

:commit
REM ---------- 3. 提交并推送 ----------
echo [步骤 3/3] 提交并推送...
git add -A
git commit -q -m "v8.4: Morning Mist 视觉重构 + 字号放大"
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
echo   !REPO!
echo ============================================

:end
echo.
pause
