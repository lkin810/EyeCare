// ============================================================================
//  ec_ui.h - UI 窗口过程与绘制入口
// ============================================================================
#pragma once
#include "ec_config.h"

// 主窗口
struct LayoutRects {
    RECT btnLog, btnStats, btnMin, btnClose;
    RECT btnReset;
    RECT breakSwitch;
    RECT radioCustom, radio2020;
    RECT hourDec, hourInc, minDec, minInc, restDec, restInc;
    RECT autoSwitch, floatSwitch;
    // 供绘制使用的分区坐标
    int margin, cardW;
    int timeY, timeH, breakY, quickY;
};
void ComputeLayout(int W, int H, LayoutRects& out);

LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void PaintDoubleBuffer(HWND hWnd);
void DrawToBuffer(int W, int H);
int  HitTest(int mx, int my);

// 休息遮罩
LRESULT CALLBACK BreakOverlayProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void ShowBreakOverlay();
void CloseBreakOverlay();
void PaintBreakOverlay(HWND hWnd);
void DrawBreakToBuffer(int W, int H);

// 悬浮球
LRESULT CALLBACK FloatBallProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void ShowFloatBall();
void HideFloatBall();
void UpdateFloatBall();
void DrawFloatBallToBuffer(int W, int H);
void FreeFloatDIB();   // DPI 变更时由主窗口调用，释放悬浮球 DIB

// 统计弹窗
LRESULT CALLBACK StatsPopupProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void ShowStatsPopup();
void CloseStatsPopup();
void PaintStatsPopup(HWND hWnd);
void DrawStatsToBuffer(int W, int H);
