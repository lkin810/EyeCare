# ============================================================================
#  EyeCare v8.4 Morning Mist - 纯护眼提醒版（CMake 构建）
#  支持 MSVC 与 MinGW-w64 交叉编译
# ============================================================================
cmake_minimum_required(VERSION 3.15)
project(EyeCare VERSION 8.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 中文 UTF-8 源码支持
if(MSVC)
    add_compile_options(/utf-8 /W4 /EHsc)
else()
    add_compile_options(-Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

# 资源文件（如存在）
set(RES_FILE "")
if(WIN32)
    if(MSVC)
        enable_language(RC)
        set(RES_FILE ${CMAKE_CURRENT_SOURCE_DIR}/EyeCare.rc)
    else()
        # MinGW: 由 windres 生成
        find_program(WINDRES NAMES x86_64-w64-mingw32-windres windres)
        if(WINDRES)
            add_custom_command(
                OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/EyeCare.res.o
                COMMAND ${WINDRES} ${CMAKE_CURRENT_SOURCE_DIR}/EyeCare.rc -O coff -o ${CMAKE_CURRENT_BINARY_DIR}/EyeCare.res.o
                DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/EyeCare.rc ${CMAKE_CURRENT_SOURCE_DIR}/resource.h
            )
            set(RES_FILE ${CMAKE_CURRENT_BINARY_DIR}/EyeCare.res.o)
        endif()
    endif()
endif()

set(SOURCES
    src/ec_config.cpp
    src/ec_core.cpp
    src/ec_notify.cpp
    src/ec_render.cpp
    src/ec_ui_main.cpp
    src/ec_ui_break.cpp
    src/ec_ui_float.cpp
    src/ec_ui_stats.cpp
    src/ec_app.cpp
)

add_executable(EyeCare WIN32 ${SOURCES} ${RES_FILE})

target_include_directories(EyeCare PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(EyeCare PRIVATE
    gdiplus ole32 shell32 comctl32 winmm advapi32 shfolder wtsapi32 dwmapi
)

if(MSVC)
    set_target_properties(EyeCare PROPERTIES
        VS_GLOBAL_WindowsTargetPlatformVersion "10.0"
        OUTPUT_NAME "EyeCare")
else()
    # -municode: 让 MinGW CRT 使用 wWinMain 入口（与 MSVC Unicode 入口一致）
    target_link_options(EyeCare PRIVATE -static -mwindows -municode)
endif()

message(STATUS "EyeCare v8.4 Morning Mist 配置完成 (${CMAKE_CXX_COMPILER_ID})")
