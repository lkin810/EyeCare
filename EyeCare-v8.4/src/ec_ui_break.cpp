// ============================================================================
//  ec_ui_break.cpp - 全屏休息遮罩（像素翻页时钟风格）
// ============================================================================
#include "ec_ui.h"
#include "ec_core.h"
#include "ec_notify.h"
#include "ec_render.h"

static const WCHAR* BREAK_WND_CLASS = L"EyeCareBreakOverlay";

// --- 翻页数字位图 ------------------------------------------------------------
static const BYTE g_pixelDigits[10][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x0E,0x10,0x10,0x1F}, {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
};

static void DrawPixelDigit(Gdiplus::Graphics* g, int ox, int oy, int digit, int pxSize, int gap, Gdiplus::Brush* onBrush, Gdiplus::Brush* offBrush) {
    if (digit < 0 || digit > 9) return;
    const BYTE* rows = g_pixelDigits[digit]; int cellSize = pxSize + gap;
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 5; c++) {
            int px = ox + c * cellSize, py = oy + r * cellSize;
            g->FillRectangle(((rows[r] >> (4 - c)) & 1) ? onBrush : offBrush, px, py, pxSize, pxSize);
        }
}

static void DrawPixelColon(Gdiplus::Graphics* g, int ox, int oy, int pxSize, int gap, BOOL visible, Gdiplus::Brush* onBrush, Gdiplus::Brush* offBrush) {
    int cellSize = pxSize + gap; Gdiplus::Brush* brush = visible ? onBrush : offBrush;
    g->FillRectangle(brush, ox, oy + 2 * cellSize, pxSize, pxSize);
    g->FillRectangle(brush, ox, oy + 4 * cellSize, pxSize, pxSize);
}

// ---------------------------------------------------------------------------
//  绘制
// ---------------------------------------------------------------------------
void DrawBreakToBuffer(int W, int H) {
    if (!g_hBreakDC) return;
    Gdiplus::Graphics graphics(g_hBreakDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintSingleBitPerPixelGridFit);
    // 深色背景 + 极淡网格，去掉扫描线（降低噪点）
    Gdiplus::SolidBrush bgBrush(Argb(C::OVERLAY_BG)); graphics.FillRectangle(&bgBrush, 0, 0, W, H);
    {
        Gdiplus::SolidBrush dotBrush(Argb(0xFF22322A)); int gridSpacing = 36;
        for (int y = gridSpacing; y < H; y += gridSpacing)
            for (int x = gridSpacing; x < W; x += gridSpacing) graphics.FillRectangle(&dotBrush, x, y, 2, 2);
    }

    int cx = W / 2, cy = H / 2 - 40; int pxSize = H / 55;
    if (pxSize < 6) pxSize = 6;
    if (pxSize > 20) pxSize = 20;
    int gap = (pxSize + 2) / 4; if (gap < 1) gap = 1; int cellSize = pxSize + gap;
    int digitW = 5 * cellSize, digitH = 7 * cellSize, colonW = cellSize, digitGap = cellSize;

    int totalSec = g_breakCountdown; if (totalSec < 0) totalSec = 0;
    int m1 = (totalSec / 600) % 10, m2 = (totalSec / 60) % 10, s1 = (totalSec % 60) / 10, s2 = totalSec % 10;
    int clockW = 4 * digitW + 3 * digitGap + colonW; int clockX = cx - clockW / 2, clockY = cy - digitH / 2;
    {
        Gdiplus::SolidBrush cardBg(Argb(0xFF22352A)); int cardPad = pxSize * 2;
        graphics.FillRectangle(&cardBg, clockX - cardPad, clockY - cardPad, 2 * digitW + digitGap + cardPad * 2, digitH + cardPad * 2);
        int rightX = clockX + 2 * digitW + 2 * digitGap + colonW;
        graphics.FillRectangle(&cardBg, rightX - cardPad, clockY - cardPad, 2 * digitW + digitGap + cardPad * 2, digitH + cardPad * 2);
        Gdiplus::Pen cardBorder(Argb(WithAlpha(C::OVERLAY_O, 0x80)), 2);
        graphics.DrawRectangle(&cardBorder, clockX - cardPad, clockY - cardPad, 2 * digitW + digitGap + cardPad * 2, digitH + cardPad * 2);
        graphics.DrawRectangle(&cardBorder, rightX - cardPad, clockY - cardPad, 2 * digitW + digitGap + cardPad * 2, digitH + cardPad * 2);
        Gdiplus::Pen flipLine(Argb(0xFF141E18), 2); int midY = clockY + digitH / 2;
        graphics.DrawLine(&flipLine, clockX - cardPad, midY, clockX + 2 * digitW + digitGap + cardPad, midY);
        graphics.DrawLine(&flipLine, rightX - cardPad, midY, rightX + 2 * digitW + digitGap + cardPad, midY);
    }
    Gdiplus::SolidBrush onBrush(Argb(C::OVERLAY_O)), offBrush(Argb(C::OVERLAY_DIM));
    int dx = clockX; DrawPixelDigit(&graphics, dx, clockY, m1, pxSize, gap, &onBrush, &offBrush);
    dx += digitW + digitGap; DrawPixelDigit(&graphics, dx, clockY, m2, pxSize, gap, &onBrush, &offBrush);
    dx += digitW + digitGap; { DrawPixelColon(&graphics, dx + (colonW - pxSize) / 2, clockY, pxSize, gap, (totalSec % 2 == 0), &onBrush, &offBrush); dx += colonW + digitGap; }
    DrawPixelDigit(&graphics, dx, clockY, s1, pxSize, gap, &onBrush, &offBrush);
    dx += digitW + digitGap; DrawPixelDigit(&graphics, dx, clockY, s2, pxSize, gap, &onBrush, &offBrush);
    {
        int barY = clockY + digitH + pxSize * 4, barW = clockW;
        Gdiplus::SolidBrush barBg(Argb(0xFF28382E)); graphics.FillRectangle(&barBg, clockX, barY, barW, 4);
        if (g_breakTotalTime > 0) {
            int fillW = (int)(barW * (1.0f - (float)g_breakCountdown / g_breakTotalTime));
            if (fillW > 0) { Gdiplus::SolidBrush barFill(Argb(C::OVERLAY_O)); graphics.FillRectangle(&barFill, clockX, barY, fillW, 4); }
        }
    }
    {
        Gdiplus::Font titleFont(L"Microsoft YaHei", (float)(pxSize * 2.5), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush titleBrush(Argb(C::OVERLAY_O));
        Gdiplus::StringFormat sf; sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        graphics.DrawString(L"休息一下", -1, &titleFont, Gdiplus::RectF((float)(cx - 200), (float)(clockY - pxSize * 7), 400.0f, 50.0f), &sf, &titleBrush);
    }
    {
        const WCHAR* tips[] = { L"远看窗外 20 英尺的地方", L"让眼睛得到充分休息", L"起身活动，拉伸身体", L"闭眼深呼吸，放松肩颈", L"远近交替注视，锻炼睫状肌" };
        int tipIdx = (g_breakTotalTime - g_breakCountdown) % 5;
        Gdiplus::Font tipFont(L"Microsoft YaHei", (float)(pxSize * 1.2), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush tipBrush(Argb(0xFF849486));  // 绿灰提示文字
        Gdiplus::StringFormat sf; sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        int tipY = clockY + digitH + pxSize * 6;
        graphics.DrawString(tips[tipIdx], -1, &tipFont, Gdiplus::RectF((float)(cx - 300), (float)tipY, 600.0f, 30.0f), &sf, &tipBrush);
    }
    {
        int btnW = S(200), btnH = S(48), btnX = (W - btnW) / 2, btnY = H - S(120); BOOL hovered = (g_hoverBreakBtn == 1);
        Gdiplus::SolidBrush btnBg(Argb(hovered ? C::OVERLAY_O : 0xFF28382E)); graphics.FillRectangle(&btnBg, btnX, btnY, btnW, btnH);
        Gdiplus::Pen borderPen(Argb(C::OVERLAY_O), 2); graphics.DrawRectangle(&borderPen, btnX, btnY, btnW, btnH);
        Gdiplus::Font btnFont(L"Microsoft YaHei", SF(16), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush btnText(Argb(hovered ? 0xFF141E18 : C::OVERLAY_O));
        Gdiplus::StringFormat sf; sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        graphics.DrawString(L"[ ESC ] 跳过", -1, &btnFont, Gdiplus::RectF((float)btnX, (float)btnY, (float)btnW, (float)btnH), &sf, &btnText);
    }
}

void PaintBreakOverlay(HWND hWnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hWnd, &ps);
    RECT rc; GetClientRect(hWnd, &rc); int W = rc.right, H = rc.bottom;
    if (!g_hBreakDC || g_breakBufW != W || g_breakBufH != H) CreateBuffer(hdc, W, H, g_hBreakBmp, g_hBreakDC, g_breakBufW, g_breakBufH);
    DrawBreakToBuffer(W, H); BitBlt(hdc, 0, 0, W, H, g_hBreakDC, 0, 0, SRCCOPY);
    EndPaint(hWnd, &ps);
}

// ---------------------------------------------------------------------------
//  生命周期
// ---------------------------------------------------------------------------
LRESULT CALLBACK BreakOverlayProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: PaintBreakOverlay(hWnd); return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam);
        RECT rc; GetClientRect(hWnd, &rc);
        int btnW = S(200), btnH = S(48), btnX = (rc.right - btnW) / 2, btnY = rc.bottom - S(120);
        if (mx >= btnX && mx <= btnX + btnW && my >= btnY && my <= btnY + btnH) CloseBreakOverlay();
        return 0;
    }
    case WM_MOUSEMOVE: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam);
        RECT rc; GetClientRect(hWnd, &rc);
        int btnW = S(200), btnH = S(48), btnX = (rc.right - btnW) / 2, btnY = rc.bottom - S(120);
        int nh = (mx >= btnX && mx <= btnX + btnW && my >= btnY && my <= btnY + btnH) ? 1 : 0;
        if (nh != g_hoverBreakBtn) { g_hoverBreakBtn = nh; InvalidateRect(hWnd, NULL, FALSE); }
        SetCursor(LoadCursorW(NULL, nh ? MAKEINTRESOURCEW(32649) : MAKEINTRESOURCEW(32512)));
        return 0;
    }
    case WM_TIMER:
        if (wParam == TIMER_BREAK_COUNT) {
            g_breakCountdown--;
            if (g_breakCountdown <= 0) {
                CloseBreakOverlay();
                ShowTrayBalloon(L"休息结束", L"休息完毕，继续加油！");
                NotifyManager::Fire(NotifyManager::KEY_BREAK_DONE, L"休息结束", L"休息完毕，继续加油！", time(NULL));
                MessageBeep(MB_ICONINFORMATION);
                return 0;
            }
            InvalidateRect(hWnd, NULL, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { if ((g_breakTotalTime - g_breakCountdown) >= 5) CloseBreakOverlay(); return 0; }
        break;
    case WM_CLOSE: CloseBreakOverlay(); return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void ShowBreakOverlay() {
    if (g_hWndBreak && IsWindow(g_hWndBreak)) { SetForegroundWindow(g_hWndBreak); return; }
    g_breakTotalTime = GetBreakRestSec(); g_breakCountdown = g_breakTotalTime;
    EC_LOGF(L"BREAK_SHOW: 休息遮罩打开 (总时长=%ds)", g_breakTotalTime);
    int screenX = GetSystemMetrics(SM_XVIRTUALSCREEN), screenY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int screenW = GetSystemMetrics(SM_CXVIRTUALSCREEN), screenH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    g_hWndBreak = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, BREAK_WND_CLASS, L"护眼助手 - 休息", WS_POPUP | WS_VISIBLE,
                                  screenX, screenY, screenW, screenH, NULL, NULL, g_hInst, NULL);
    if (g_hWndBreak) {
        ShowWindow(g_hWndBreak, SW_SHOW); SetForegroundWindow(g_hWndBreak);
        MessageBeep(MB_ICONEXCLAMATION);
        SetTimer(g_hWndBreak, TIMER_BREAK_COUNT, BREAK_COUNT_INTERVAL, NULL);
    }
}

void CloseBreakOverlay() {
    BOOL wasActive = (g_hWndBreak && IsWindow(g_hWndBreak));
    if (wasActive) { KillTimer(g_hWndBreak, TIMER_BREAK_COUNT); DestroyWindow(g_hWndBreak); g_hWndBreak = NULL; }
    FreeBuffer(g_hBreakBmp, g_hBreakDC, g_breakBufW, g_breakBufH);
    if (wasActive) {
        g_todayStats.breakTotal++;
        if (g_breakCountdown > 0) {
            g_todayStats.breakSkip++;
            EC_LOGF(L"BREAK_CLOSE: 跳过休息 (剩余 %ds)", g_breakCountdown);
        } else {
            g_todayStats.breakComplete++;
            g_continuousMinutes = 0;
            g_lastWarnBalloonMin = 0; g_warnedAt90Min = FALSE;
            NotifyManager::ResetCycle();
            EC_LOG(L"BREAK_CLOSE: 休息完成 (continuous_minutes 已重置)");
        }
        SaveStats();
    }
    g_lastBreakEnd = time(NULL); UpdateCountdown();
    if (g_hWndMain) InvalidateRect(g_hWndMain, NULL, FALSE);
}
