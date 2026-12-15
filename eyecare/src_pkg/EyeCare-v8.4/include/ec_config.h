// ============================================================================
//  ec_config.h - EyeCare v8.4 Morning Mist 全局配置、常量与状态声明
//  纯护眼提醒版：已移除蓝光过滤子系统
// ============================================================================
#pragma once

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
// MinGW 的 strsafe.h 会把 wsprintf/wcscpy 等重定义为"报错桩"强制改用安全函数，
// 而本项目沿用 v7.8 已在 MSVC 下验证的写法。定义此宏让两边编译器行为一致。
#ifndef STRSAFE_NO_DEPRECATE
#define STRSAFE_NO_DEPRECATE
#endif
#include <strsafe.h>
#include <wtsapi32.h>
#include <dwmapi.h>
#include <ctime>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <vector>
#include <string>

#include "resource.h"

// ---------------------------------------------------------------------------
//  版本
// ---------------------------------------------------------------------------
#define EC_VERSION_MAJOR 8
#define EC_VERSION_MINOR 4
#define EC_VERSION_PATCH 0
#define EC_VERSION_STR   L"v8.4 Morning Mist"

// ---------------------------------------------------------------------------
//  DWM 常量（兼容旧 SDK）
// ---------------------------------------------------------------------------
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

// ---------------------------------------------------------------------------
//  颜色 — Morning Mist（v8.4 视觉重构）
//  目标：干净、明亮、有层次。背景由灰扑扑的暖灰绿改为浅雾绿，
//  卡片纯白 + 极淡边框 + 单层柔和阴影，主色更清晰，文字对比度更高。
//  保留历史常量名以确保零编译破坏。
// ---------------------------------------------------------------------------
namespace C {
    constexpr DWORD O         = 0xFF2E7D5B;   // 主色 / 强调绿
    constexpr DWORD O2        = 0xFF226347;   // 主色深一档
    constexpr DWORD O3        = 0xFF184B35;   // 主色更深
    constexpr DWORD O4        = 0xFF6FAE8B;   // 主色浅
    constexpr DWORD O5        = 0xFFE8F3EB;   // 主色极浅底
    constexpr DWORD O_LT      = 0xFF9CCFB0;   // 主色亮
    constexpr DWORD O_BG      = 0xFFF0F7F2;   // 主色悬浮底

    constexpr DWORD SAGE      = 0xFF3C8C63;   // 鼠尾草绿（开关/绿灯）
    constexpr DWORD SAGE_DARK = 0xFF2C7050;
    constexpr DWORD SAGE_LT   = 0xFFB8DCC7;
    constexpr DWORD SAGE_BG   = 0xFFEAF5ED;   // 选中卡片底

    constexpr DWORD INK       = 0xFF1E3025;   // 主文字
    constexpr DWORD INK_CORE  = 0xFF132218;
    constexpr DWORD I2        = 0xFF5D7264;   // 次文字
    constexpr DWORD I3        = 0xFF9BAA9E;   // 弱文字

    constexpr DWORD BG        = 0xFFF3F7F2;   // 背景渐变顶：浅雾绿
    constexpr DWORD BG2       = 0xFFE8F0E7;   // 背景渐变底
    constexpr DWORD SURFACE   = 0xFFFFFFFF;   // 卡片：纯白
    constexpr DWORD SURF2     = 0xFFF8FBF7;   // 卡片浅渐变底
    constexpr DWORD SURF3     = 0xFFF0F5F0;   // 禁用/次级卡底

    constexpr DWORD BORDER    = 0xFFE3EBE2;   // 极淡边框
    constexpr DWORD BORDER2   = 0xFFC6D5C8;   // 边框深一档
    constexpr DWORD GRID      = 0x18C6D5C8;   // 网格线（低 alpha）

    // 柔和阴影：单层扩散，取代旧版双层厚阴影
    constexpr DWORD SHADOW    = 0x141A2E22;
    constexpr DWORD SHADOW_DK = 0x0A1A2E22;

    constexpr DWORD TEXT_MAIN = 0xFF1E3025;
    constexpr DWORD TEXT_DIM  = 0xFF7B8D80;   // 次要文字
    constexpr DWORD TEXT_DARK = 0xFF5D7264;
    constexpr DWORD TEXT_ON_O = 0xFFFFFFFF;

    constexpr DWORD SWITCH_ON  = 0xFF3C8C63;
    constexpr DWORD SWITCH_OFF = 0xFFD8E1D9;
    constexpr DWORD SWITCH_KNOB= 0xFFFFFFFF;

    constexpr DWORD TRACK_BG   = 0xFFE4ECE4;
    constexpr DWORD TRACK_FILL = 0xFF3C8C63;

    constexpr DWORD BTN_GHOST  = 0x00FFFFFF;
    constexpr DWORD BTN_MINUS  = 0xFFF8FBF7;
    constexpr DWORD BTN_MINUS_H= 0xFFE8F3EB;

    constexpr DWORD DIVIDER    = 0xFFEAF0E9;
    constexpr DWORD BEVEL_LT   = 0xFFFCFEFB;
    constexpr DWORD BEVEL_DK   = 0xFFD3DED4;
    constexpr DWORD CLOSE_RED  = 0xFFC2605A;

    constexpr DWORD OVERLAY_BG = 0xFF16241B;   // 休息遮罩：深墨绿
    constexpr DWORD OVERLAY_O  = 0xFF7FC49C;
    constexpr DWORD OVERLAY_DIM= 0xFF2A3C30;

    constexpr DWORD WARN       = 0xFFD2953E;   // 暖琥珀（警告）
    constexpr DWORD DANGER     = 0xFFC2605A;   // 收敛砖红（危险）

    constexpr DWORD TEXT_PRIMARY   = INK;
    constexpr DWORD TEXT_SECONDARY = I2;
    constexpr DWORD TEXT_MUTED     = TEXT_DIM;
    constexpr DWORD TEXT_FAINT     = TEXT_DARK;

    constexpr DWORD BG_TOP      = BG;
    constexpr DWORD BG_BOTTOM   = BG2;
    constexpr DWORD CARD_TOP    = SURFACE;
    constexpr DWORD CARD_BOTTOM = SURF2;
    constexpr DWORD SHADOW_NEAR = SHADOW;
    constexpr DWORD SHADOW_FAR  = SHADOW_DK;
}

static inline Gdiplus::Color Argb(DWORD c) { return Gdiplus::Color(c); }
static inline DWORD WithAlpha(DWORD color, BYTE alpha) {
    return (color & 0x00FFFFFF) | ((DWORD)alpha << 24);
}

// ---------------------------------------------------------------------------
//  排版角色
// ---------------------------------------------------------------------------
namespace Typo {
    enum Role {
        HERO_TIME, COUNTDOWN, BIG_NUM, APP_TITLE, SECTION_HEAD,
        VALUE_NUM, SUBTITLE, BUTTON_TEXT, BODY, LABEL,
        CAPTION, TINY, MINI, ROLE_COUNT
    };
    struct Config { int baseSize; BOOL bold; };
    // v8.4：全档字号上调约 12%，缓解 125% DPI 下小字号抗锯齿糊化（发虚）
    constexpr Config CFG[] = {
        {38, FALSE}, {32, FALSE}, {23, TRUE}, {20, TRUE}, {18, TRUE},
        {19, TRUE},  {18, FALSE}, {16, TRUE}, {15, FALSE}, {16, TRUE},
        {13, FALSE}, {13, FALSE}, {12, FALSE},
    };
}

// ---------------------------------------------------------------------------
//  主题策略
// ---------------------------------------------------------------------------
struct Theme {
    // v8.2：orbAccent/orbSage 改为 bgTop/bgBottom，用于静态渐变厚底
    DWORD bg, bgTop, bgBottom, cardFill, cardShadow, cardEdge, btnShadow, border;
    void (*drawCard)(Gdiplus::Graphics* g, int x, int y, int w, int h, int r);
    void (*drawAccentCard)(Gdiplus::Graphics* g, int x, int y, int w, int h, int r, DWORD fill, DWORD border);
    void (*drawBackground)(Gdiplus::Graphics* g, int W, int H);
};

// ---------------------------------------------------------------------------
//  布局 / 定时器常量
// ---------------------------------------------------------------------------
#define TIMER_BREAK_CHECK   1
#define TIMER_BREAK_COUNT   2
#define TIMER_SCREEN_TIME   3
#define TIMER_COUNTDOWN     4
#define TIMER_FLOAT_BALL    5

#define BREAK_CHECK_INTERVAL  60000
#define BREAK_COUNT_INTERVAL  1000
#define SCREEN_TIME_INTERVAL  60000
#define COUNTDOWN_INTERVAL    1000
#define FLOAT_BALL_INTERVAL   50

#define BW  720
// v8.4：字号上调后同步抬高窗口，保证面板内部不挤压
#define BH  556

#define HEADER_H      58
#define TIME_PANEL_H  188
#define QUICKSET_H    48

#define MX  28
#define MY  12
#define SECTION_GAP 10

#define CARD_RADIUS 14
#define BTN_RADIUS  9
#define SWITCH_W    48
#define SWITCH_H    26
#define SWITCH_SM_W 40
#define SWITCH_SM_H 22

#define FLOAT_BALL_SIZE     80
#define REST_DURATION_202020 20

// ---------------------------------------------------------------------------
//  数据结构（v8.0：移除 brightness / filterMode / enableFilter）
// ---------------------------------------------------------------------------
struct AppSettings {
    int  breakHours;
    int  breakMinutes;
    int  breakRestSec;
    int  breakPreset;      // 0=自定义, 1=20-20-20
    BOOL enableBreak;
    BOOL autoStart;
    BOOL showFloatBall;
};

struct DailyStats {
    int year, month, day;
    int screenMinutes;
    int breakTotal, breakComplete, breakSkip;
};

struct StatEntry { int y, m, d, sm, bt, bc, bs; };

enum SectionID {
    SEC_HEADER = 0,
    SEC_TIME,
    SEC_BREAK,
    SEC_QUICK,
    SEC_COUNT
};

struct SectionDef {
    int baseHeight;
    int gapWeight;
    int computedY;
    int computedH;
};

// ---------------------------------------------------------------------------
//  全局状态：单一所有权在 ec_config.cpp 定义，其余模块 extern 引用
// ---------------------------------------------------------------------------
extern AppSettings      g_settings;
extern DailyStats       g_todayStats;
extern WCHAR            g_exePath[MAX_PATH];
extern WCHAR            g_statsPath[MAX_PATH];
extern HINSTANCE        g_hInst;
extern HICON            g_hIconApp;
extern NOTIFYICONDATAW  g_nid;
extern HANDLE           g_hMutex;
extern ULONG_PTR        g_gdiplusToken;
extern BOOL             g_useDwmAcrylic;
extern float            g_dpiScale;

extern HWND  g_hWndMain;
extern HWND  g_hWndBreak;
extern HWND  g_hWndStats;
extern HWND  g_hWndFloat;

extern time_t   g_lastBreakEnd;
extern int      g_breakCountdown;
extern int      g_breakTotalTime;
extern int      g_screenMinutes;
extern int      g_nextBreakSec;
extern int      g_continuousMinutes;
extern int      g_lastWarnBalloonMin;
extern BOOL     g_warnedAt90Min;
extern BOOL     g_isIdle;
extern BOOL     g_isLocked;
extern ULONGLONG g_idleStartTick;

extern int  g_hoverBtn;
extern int  g_hoverBreakBtn;

extern HBITMAP g_hBufferBmp, g_hBreakBmp, g_hStatsBmp;
extern HDC     g_hBufferDC,  g_hBreakDC,  g_hStatsDC;
extern int     g_bufW, g_bufH, g_breakBufW, g_breakBufH, g_statsBufW, g_statsBufH;

extern HBITMAP g_hFloatDIB;
extern HDC     g_hFloatDIBDC;
extern void*   g_floatDIBBits;
extern int     g_floatDIBW, g_floatDIBH;
extern BOOL    g_floatBallVisible;
extern POINT   g_floatBallPos;

extern SectionDef g_sections[SEC_COUNT];
extern Theme*     g_theme;

// ---------------------------------------------------------------------------
//  通用工具
// ---------------------------------------------------------------------------
static inline int S(int v)     { return (int)(v * g_dpiScale + 0.5f); }
static inline float SF(float v){ return v * g_dpiScale; }

void SafeLocalTime(time_t t, struct tm* out);
void BakeLayout(int windowH);

// ---------------------------------------------------------------------------
//  多显示器 / 屏幕自适应工具（v8.2 加固）
// ---------------------------------------------------------------------------
float GetDpiScaleForPoint(POINT pt);        // 取屏幕点所在显示器的 DPI 缩放（Per-Monitor 感知）
void  ClampRectToWorkArea(RECT& rc, int margin);  // 把矩形约束到最近显示器工作区（避开任务栏/不越界）
