#!/bin/bash
# =============================================================
#  EyeCare v8.4 - Linux 交叉编译（llvm-mingw / mingw-w64）
#  用法: bash build.sh
# =============================================================
set -e

CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}

command -v "$CXX" >/dev/null 2>&1 || { echo "错误: 未找到 $CXX，请先安装 mingw-w64"; exit 1; }

echo "============================================"
echo "  EyeCare v8.4 (纯护眼提醒版) - 交叉编译"
echo "============================================"

echo "[1/2] 编译资源..."
RES=""
if command -v "$WINDRES" >/dev/null 2>&1; then
    "$WINDRES" EyeCare.rc -O coff -o EyeCare.res.o
    RES=EyeCare.res.o
    echo "  资源已编译"
else
    echo "  windres 未找到，跳过资源（exe 将无图标/版本信息）"
fi

echo "[2/2] 编译并链接..."
SOURCES="src/ec_config.cpp src/ec_core.cpp src/ec_notify.cpp src/ec_render.cpp src/ec_ui_main.cpp src/ec_ui_break.cpp src/ec_ui_float.cpp src/ec_ui_stats.cpp src/ec_app.cpp"

"$CXX" -static -mwindows -municode -O2 -std=c++17 \
    -Wall -Wextra \
    -finput-charset=UTF-8 -fexec-charset=UTF-8 \
    -DUNICODE -D_UNICODE \
    -Iinclude -I. \
    $SOURCES $RES \
    -lgdiplus -lole32 -lshell32 -lcomctl32 -lwinmm -ladvapi32 -lshfolder -lwtsapi32 -ldwmapi \
    -o EyeCare.exe

if [ -f EyeCare.exe ]; then
    echo ""
    echo "============================================"
    echo "  构建成功"
    echo "============================================"
    ls -lh EyeCare.exe
    rm -f EyeCare.res.o
else
    echo "构建失败"; exit 1
fi
