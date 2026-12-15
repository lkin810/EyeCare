// ============================================================================
//  ec_config.cpp - 全局状态定义（单一所有权）+ 通用工具 + 布局引擎
// ============================================================================
#include "ec_config.h"

// --- 全局状态定义 -----------------------------------------------------------
AppSettings      g_settings;
DailyStats       g_todayStats;
WCHAR            g_exePath[MAX_PATH] = {};
WCHAR            g_statsPath[MAX_PATH] = {};
HINSTANCE        g_hInst = NULL;
HICON            g_hIconApp = NULL;
NOTIFYICONDATAW  g_nid = {};
HANDLE           g_hMutex = NULL;
ULONG_PTR        g_gdiplusToken = 0;
BOOL             g_useDwmAcrylic = FALSE;
float            g_dpiScale = 1.0f;

HWND  g_hWndMain = NULL;
HWND  g_hWndBreak = NULL;
HWND  g_hWndStats = NULL;
HWND  g_hWndFloat = NULL;

time_t   g_lastBreakEnd = 0;
int      g_breakCountdown = 0;
int      g_breakTotalTime = 0;
int      g_screenMinutes = 0;
int      g_nextBreakSec = 0;
int      g_continuousMinutes = 0;
int      g_lastWarnBalloonMin = 0;
BOOL     g_warnedAt90Min = FALSE;
BOOL     g_isIdle = FALSE;
BOOL     g_isLocked = FALSE;
ULONGLONG g_idleStartTick = 0;

int  g_hoverBtn = 0;
int  g_hoverBreakBtn = 0;

HBITMAP g_hBufferBmp = NULL, g_hBreakBmp = NULL, g_hStatsBmp = NULL;
HDC     g_hBufferDC = NULL,  g_hBreakDC = NULL,  g_hStatsDC = NULL;
int     g_bufW = 0, g_bufH = 0, g_breakBufW = 0, g_breakBufH = 0, g_statsBufW = 0, g_statsBufH = 0;

HBITMAP g_hFloatDIB = NULL;
HDC     g_hFloatDIBDC = NULL;
void*   g_floatDIBBits = NULL;
int     g_floatDIBW = 0, g_floatDIBH = 0;
BOOL    g_floatBallVisible = TRUE;
POINT   g_floatBallPos = { -1, -1 };

// v8.0：移除 SEC_FILTER 后仅剩 4 个区块
SectionDef g_sections[SEC_COUNT] = {
    /* SEC_HEADER */ { HEADER_H,     1, 0, 0 },
    /* SEC_TIME   */ { TIME_PANEL_H, 1, 0, 0 },
    /* SEC_BREAK  */ { 200,          1, 0, 0 },
    /* SEC_QUICK  */ { QUICKSET_H,   1, 0, 0 },
};

static const int BOTTOM_GAP_WEIGHT = 1;

Theme* g_theme = NULL;

// --- 通用工具 ---------------------------------------------------------------
void SafeLocalTime(time_t t, struct tm* out) {
#ifdef _MSC_VER
    localtime_s(out, &t);
#else
    struct tm* tmp = localtime(&t);
    if (tmp) *out = *tmp;
    else memset(out, 0, sizeof(struct tm));
#endif
}

// --- 布局引擎 ---------------------------------------------------------------
void BakeLayout(int windowH) {
    int contentH = 0;
    for (int i = 0; i < SEC_COUNT; i++) {
        g_sections[i].computedH = S(g_sections[i].baseHeight);
        contentH += g_sections[i].computedH;
    }
    int totalWeight = BOTTOM_GAP_WEIGHT;
    for (int i = 0; i < SEC_COUNT; i++) totalWeight += g_sections[i].gapWeight;
    int remainingSpace = windowH - contentH;
    if (remainingSpace < 0) remainingSpace = 0;
    int unitGap = (totalWeight > 0) ? (remainingSpace / totalWeight) : 0;

    int curY = 0;
    for (int i = 0; i < SEC_COUNT; i++) {
        curY += unitGap * g_sections[i].gapWeight;
        g_sections[i].computedY = curY;
        curY += g_sections[i].computedH;
    }
}
