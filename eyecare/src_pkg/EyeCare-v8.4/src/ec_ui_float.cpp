// ============================================================================
//  ec_ui_float.cpp - 浮动倒计时球（Jelly Wave DIB 渲染）
//  v8.0：移除「休息关闭时显示亮度百分比」分支，改为显示「--」
// ============================================================================
#include "ec_ui.h"
#include "ec_core.h"
#include "ec_render.h"

static const WCHAR* FLOAT_WND_CLASS = L"EyeCareFloatBall";

static void CreateFloatDIB(int w, int h) {
    if (g_hFloatDIB) { DeleteObject(g_hFloatDIB); g_hFloatDIB = NULL; }
    if (g_hFloatDIBDC) { DeleteDC(g_hFloatDIBDC); g_hFloatDIBDC = NULL; }
    g_floatDIBBits = NULL;
    BITMAPINFO bmi = {}; bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w; bmi.bmiHeader.biHeight = -h; bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;
    HDC screenDC = GetDC(NULL); g_hFloatDIBDC = CreateCompatibleDC(screenDC);
    g_hFloatDIB = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, &g_floatDIBBits, NULL, 0);
    ReleaseDC(NULL, screenDC);
    if (!g_hFloatDIB || !g_floatDIBBits) {
        if (g_hFloatDIB) { DeleteObject(g_hFloatDIB); g_hFloatDIB = NULL; }
        if (g_hFloatDIBDC) { DeleteDC(g_hFloatDIBDC); g_hFloatDIBDC = NULL; }
        g_floatDIBW = 0; g_floatDIBH = 0; return;
    }
    SelectObject(g_hFloatDIBDC, g_hFloatDIB); g_floatDIBW = w; g_floatDIBH = h;
}

void FreeFloatDIB() {
    if (g_hFloatDIB) { DeleteObject(g_hFloatDIB); g_hFloatDIB = NULL; }
    if (g_hFloatDIBDC) { DeleteDC(g_hFloatDIBDC); g_hFloatDIBDC = NULL; }
    g_floatDIBBits = NULL; g_floatDIBW = 0; g_floatDIBH = 0;
}

LRESULT CALLBACK FloatBallProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND: return TRUE;
    case WM_LBUTTONDOWN: SendMessageW(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0); return 0;
    case WM_LBUTTONDBLCLK: if (g_hWndMain) { ShowWindow(g_hWndMain, SW_SHOW); SetForegroundWindow(g_hWndMain); } return 0;
    case WM_RBUTTONUP: {
        HMENU hMenu = CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, IDM_SHOW, L"显示主窗口");
        AppendMenuW(hMenu, MF_STRING | (g_settings.enableBreak ? 0 : MF_GRAYED), IDM_TOGGLE_BREAK, L"立即休息");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING | (g_floatBallVisible ? MF_CHECKED : MF_UNCHECKED), IDM_FLOATBALL_TOGGLE, L"显示悬浮球");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"退出");
        POINT pt; GetCursorPos(&pt); SetForegroundWindow(hWnd);
        TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL); DestroyMenu(hMenu); return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_SHOW: if (g_hWndMain) { ShowWindow(g_hWndMain, SW_SHOW); SetForegroundWindow(g_hWndMain); } break;
        case IDM_TOGGLE_BREAK: ShowBreakOverlay(); break;
        case IDM_FLOATBALL_TOGGLE:
            g_floatBallVisible = !g_floatBallVisible; g_settings.showFloatBall = g_floatBallVisible;
            if (g_hWndFloat) ShowWindow(g_hWndFloat, g_floatBallVisible ? SW_SHOW : SW_HIDE);
            SaveSettings(); if (g_hWndMain) InvalidateRect(g_hWndMain, NULL, FALSE); break;
        case IDM_EXIT: if (g_hWndMain) SendMessageW(g_hWndMain, WM_CLOSE, 0, 0); break;
        }
        return 0;
    case WM_TIMER: if (wParam == TIMER_FLOAT_BALL) UpdateFloatBall(); return 0;
    case WM_MOVE: {
        RECT rc; GetWindowRect(hWnd, &rc);
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        int sz = rc.right - rc.left; BOOL moved = FALSE;
        if (rc.left < vx) { rc.left = vx; rc.right = vx + sz; moved = TRUE; }
        if (rc.top < vy) { rc.top = vy; rc.bottom = vy + sz; moved = TRUE; }
        if (rc.right > vx + vw) { rc.right = vx + vw; rc.left = rc.right - sz; moved = TRUE; }
        if (rc.bottom > vy + vh) { rc.bottom = vy + vh; rc.top = rc.bottom - sz; moved = TRUE; }
        if (moved) SetWindowPos(hWnd, NULL, rc.left, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        g_floatBallPos.x = rc.left; g_floatBallPos.y = rc.top; return 0;
    }
    case WM_NCHITTEST: return HTCAPTION;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void ShowFloatBall() {
    if (g_hWndFloat && IsWindow(g_hWndFloat)) { ShowWindow(g_hWndFloat, SW_SHOW); UpdateFloatBall(); return; }
    int sz = S(FLOAT_BALL_SIZE), screenW = GetSystemMetrics(SM_CXSCREEN), screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (g_floatBallPos.x < 0) ? (screenW - sz - 20) : g_floatBallPos.x;
    int posY = (g_floatBallPos.y < 0) ? ((screenH - sz) / 2) : g_floatBallPos.y;
    g_hWndFloat = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, FLOAT_WND_CLASS, L"EyeCareFloat", WS_POPUP | WS_VISIBLE,
                                  posX, posY, sz, sz, NULL, NULL, g_hInst, NULL);
    if (g_hWndFloat) { SetTimer(g_hWndFloat, TIMER_FLOAT_BALL, FLOAT_BALL_INTERVAL, NULL); UpdateFloatBall(); }
}

void HideFloatBall() {
    if (g_hWndFloat && IsWindow(g_hWndFloat)) { KillTimer(g_hWndFloat, TIMER_FLOAT_BALL); DestroyWindow(g_hWndFloat); g_hWndFloat = NULL; }
    FreeFloatDIB();
}

void UpdateFloatBall() {
    if (!g_hWndFloat || !IsWindow(g_hWndFloat)) return;
    RECT rc; GetClientRect(g_hWndFloat, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return;
    if (!g_hFloatDIBDC || g_floatDIBW != rc.right || g_floatDIBH != rc.bottom) CreateFloatDIB(rc.right, rc.bottom);
    if (!g_hFloatDIBDC || !g_floatDIBBits) return;
    DrawFloatBallToBuffer(rc.right, rc.bottom);
    POINT srcPt = { 0, 0 }; SIZE sz = { rc.right, rc.bottom }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_hWndFloat, NULL, NULL, &sz, g_hFloatDIBDC, &srcPt, 0, &bf, ULW_ALPHA);
}

void DrawFloatBallToBuffer(int W, int H) {
    if (!g_hFloatDIBDC) return;
    {
        Gdiplus::Graphics prep(g_hFloatDIBDC); prep.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
        Gdiplus::SolidBrush black(Argb(0xFF000000)); prep.FillRectangle(&black, 0, 0, W, H);
    }
    Gdiplus::Graphics graphics(g_hFloatDIBDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    int cx = W / 2, cy = H / 2;
    int padding = (int)(6 * g_dpiScale + 0.5f); int radius = (W - padding * 2) / 2;
    if (radius < 8) radius = 8;

    float progress = 0.0f; int intervalSec = GetBreakIntervalSec();
    if (g_settings.enableBreak && intervalSec > 0) {
        progress = (float)(intervalSec - g_nextBreakSec) / intervalSec;
        if (progress > 1.0f) progress = 1.0f;
        if (progress < 0.0f) progress = 0.0f;
    }

    // v8.2：移除 glow 呼吸光晕（含青蓝色光斑），全程静态；配色迁移至 Sage Clarity
    DWORD fillColor = C::O, fillDark = C::O2, ringColor = C::O2;
    if (progress >= 0.9f) { fillColor = C::DANGER; fillDark = 0xFF8E3A35; ringColor = 0xFF9E423D; }
    else if (progress >= 0.75f) { fillColor = C::WARN; fillDark = 0xFF9A6C24; ringColor = 0xFFAA7A28; }

    // 静态深墨绿球底（无发光）
    { Gdiplus::SolidBrush bgBrush(Argb(C::INK_CORE)); graphics.FillEllipse(&bgBrush, cx - radius, cy - radius, radius * 2, radius * 2); }
    {
        Gdiplus::GraphicsPath innerPath; innerPath.AddEllipse((Gdiplus::REAL)(cx - radius), (Gdiplus::REAL)(cy - radius), (Gdiplus::REAL)(radius * 2), (Gdiplus::REAL)(radius * 2));
        Gdiplus::PathGradientBrush innerGrad(&innerPath); innerGrad.SetCenterColor(Argb(0xFF34493C));
        Gdiplus::Color innerEdge = Argb(0xFF18241C); int cnt = 1; innerGrad.SetSurroundColors(&innerEdge, &cnt);
        graphics.FillEllipse(&innerGrad, cx - radius, cy - radius, radius * 2, radius * 2);
    }
    if (progress > 0.001f) {
        float fillH = (float)radius * 2 * progress; float fillTop = (float)(cy + radius) - fillH;
        Gdiplus::GraphicsPath clipPath;
        clipPath.AddEllipse((Gdiplus::REAL)(cx - radius + 1), (Gdiplus::REAL)(cy - radius + 1), (Gdiplus::REAL)((radius - 1) * 2), (Gdiplus::REAL)((radius - 1) * 2));
        graphics.SetClip(&clipPath);
        // v8.2：静态水平液面，移除基于 GetTickCount 的波浪呼吸动画（零动态）
        std::vector<Gdiplus::PointF> pts; pts.reserve(4);
        pts.push_back(Gdiplus::PointF((Gdiplus::REAL)(cx - radius), (Gdiplus::REAL)(cy + radius)));
        pts.push_back(Gdiplus::PointF((Gdiplus::REAL)(cx - radius), (Gdiplus::REAL)fillTop));
        pts.push_back(Gdiplus::PointF((Gdiplus::REAL)(cx + radius), (Gdiplus::REAL)fillTop));
        pts.push_back(Gdiplus::PointF((Gdiplus::REAL)(cx + radius), (Gdiplus::REAL)(cy + radius)));
        Gdiplus::GraphicsPath liquidPath; liquidPath.AddLines(&pts[0], (INT)pts.size()); liquidPath.CloseFigure();
        Gdiplus::LinearGradientBrush fillGrad(Gdiplus::Point(cx, (int)(cy + radius)), Gdiplus::Point(cx, (int)fillTop), Argb(fillDark), Argb(fillColor));
        graphics.FillPath(&fillGrad, &liquidPath);
        Gdiplus::Pen edgePen(Argb(fillColor), 1.0f); graphics.DrawPath(&edgePen, &liquidPath);
        graphics.ResetClip();
    }
    { Gdiplus::Pen ringPen(Argb(ringColor), (Gdiplus::REAL)(1.5 * g_dpiScale)); graphics.DrawEllipse(&ringPen, cx - radius, cy - radius, radius * 2, radius * 2); }
    {
        int arcR = radius + (int)(3 * g_dpiScale); float sweepAngle = progress * 360.0f;
        Gdiplus::Pen trackPen(Argb(0x18000000), (Gdiplus::REAL)(2.0 * g_dpiScale)); graphics.DrawEllipse(&trackPen, cx - arcR, cy - arcR, arcR * 2, arcR * 2);
        if (sweepAngle > 0.5f) {
            Gdiplus::Pen arcPen(Argb(fillColor), (Gdiplus::REAL)(2.0 * g_dpiScale));
            arcPen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
            graphics.DrawArc(&arcPen, cx - arcR, cy - arcR, arcR * 2, arcR * 2, -90.0f, sweepAngle);
        }
    }
    {
        WCHAR timeText[16]; int sec = g_nextBreakSec; if (sec < 0) sec = 0;
        // v8.0：移除 brightness 分支，休息关闭时显示「--」
        if (!g_settings.enableBreak) wsprintfW(timeText, L"--");
        else if (sec >= 3600) wsprintfW(timeText, L"%d:%02d", sec / 3600, (sec % 3600) / 60);
        else if (sec >= 60) wsprintfW(timeText, L"%d:%02d", sec / 60, sec % 60);
        else wsprintfW(timeText, L"%d", sec);
        float fontSize = (float)(radius * 0.52f); if (fontSize < 10) fontSize = 10; if (fontSize > 24) fontSize = 24;
        Gdiplus::Font timeFont(L"Microsoft YaHei", fontSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::StringFormat sf; sf.SetAlignment(Gdiplus::StringAlignmentCenter); sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::SolidBrush shadowBrush(Argb(0xB0000000));
        graphics.DrawString(timeText, -1, &timeFont, Gdiplus::RectF((float)(cx - radius), (float)(cy - radius + 1), (float)(radius * 2), (float)(radius * 2)), &sf, &shadowBrush);
        Gdiplus::SolidBrush textBrush(Argb(0xFFFFFFFF));
        graphics.DrawString(timeText, -1, &timeFont, Gdiplus::RectF((float)(cx - radius), (float)(cy - radius), (float)(radius * 2), (float)(radius * 2)), &sf, &textBrush);
    }
    if (g_floatDIBBits) {
        BYTE* pixels = (BYTE*)g_floatDIBBits; float fcx = (float)cx, fcy = (float)cy, fr = (float)radius;
        float innerR = fr - 2.0f, outerR = fr + 1.0f;
        float rangeInv = 1.0f / (outerR - innerR);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                BYTE* p = pixels + (y * W + x) * 4;
                float dx = (float)x - fcx, dy = (float)y - fcy, dist = sqrtf(dx * dx + dy * dy);
                float fAlpha = (dist <= innerR) ? 1.0f : (dist >= outerR) ? 0.0f : (outerR - dist) * rangeInv;
                p[3] = (BYTE)(fAlpha * 255.0f + 0.5f);
                p[0] = (BYTE)(p[0] * fAlpha + 0.5f);
                p[1] = (BYTE)(p[1] * fAlpha + 0.5f);
                p[2] = (BYTE)(p[2] * fAlpha + 0.5f);
            }
        }
    }
}
