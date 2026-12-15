// ============================================================================
//  ec_ui_stats.cpp - 7 日用眼统计弹窗
// ============================================================================
#include "ec_ui.h"
#include "ec_core.h"
#include "ec_render.h"

static const WCHAR* STATS_WND_CLASS = L"EyeCareStatsPopup";

LRESULT CALLBACK StatsPopupProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: PaintStatsPopup(hWnd); return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam); RECT rc; GetClientRect(hWnd, &rc);
        if (mx >= rc.right - S(40) && mx <= rc.right - S(16) && my >= S(14) && my <= S(38)) CloseStatsPopup();
        return 0;
    }
    case WM_KEYDOWN: if (wParam == VK_ESCAPE) { CloseStatsPopup(); return 0; } break;
    case WM_CLOSE: CloseStatsPopup(); return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void ShowStatsPopup() {
    if (g_hWndStats && IsWindow(g_hWndStats)) { SetForegroundWindow(g_hWndStats); return; }
    int popupW = S(520), popupH = S(560);
    int screenW = GetSystemMetrics(SM_CXSCREEN), screenH = GetSystemMetrics(SM_CYSCREEN);
    // v8.2 加固：统计弹窗也钳制到工作区，避免小屏下超出屏幕
    RECT rc = { (screenW - popupW) / 2, (screenH - popupH) / 2,
                (screenW - popupW) / 2 + popupW, (screenH - popupH) / 2 + popupH };
    ClampRectToWorkArea(rc, 8);
    g_hWndStats = CreateWindowExW(WS_EX_TOPMOST, STATS_WND_CLASS, L"用眼统计", WS_POPUP | WS_VISIBLE,
                                  rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                                  NULL, NULL, g_hInst, NULL);
}

void CloseStatsPopup() {
    if (g_hWndStats && IsWindow(g_hWndStats)) { DestroyWindow(g_hWndStats); g_hWndStats = NULL; }
    FreeBuffer(g_hStatsBmp, g_hStatsDC, g_statsBufW, g_statsBufH); SaveStats();
}

void PaintStatsPopup(HWND hWnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hWnd, &ps);
    RECT rc; GetClientRect(hWnd, &rc);
    if (!g_hStatsDC || g_statsBufW != rc.right || g_statsBufH != rc.bottom)
        CreateBuffer(hdc, rc.right, rc.bottom, g_hStatsBmp, g_hStatsDC, g_statsBufW, g_statsBufH);
    DrawStatsToBuffer(rc.right, rc.bottom);
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, g_hStatsDC, 0, 0, SRCCOPY);
    EndPaint(hWnd, &ps);
}

void DrawStatsToBuffer(int W, int H) {
    if (!g_hStatsDC) return;
    Gdiplus::Graphics graphics(g_hStatsDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    Gdiplus::SolidBrush bgBrush(Argb(C::BG)); graphics.FillRectangle(&bgBrush, 0, 0, W, H);
    Gdiplus::Pen edgePen(Argb(C::BORDER), 1.0f); graphics.DrawRectangle(&edgePen, 0, 0, W - 1, H - 1);
    DrawStyledText(&graphics, L"近七天使用时长 (分钟)", (float)S(40), (float)S(30), Typo::APP_TITLE, C::INK);

    int cx = W - S(28), cy = S(26);
    Gdiplus::Pen closePen(Argb(C::TEXT_DIM), 2.0f);
    graphics.DrawLine(&closePen, cx - S(6), cy - S(6), cx + S(6), cy + S(6));
    graphics.DrawLine(&closePen, cx + S(6), cy - S(6), cx - S(6), cy + S(6));

    std::vector<StatEntry> history;
    GetStatsPath();
    FILE* f = NULL; _wfopen_s(&f, g_statsPath, L"r");
    if (f) {
        WCHAR line[128];
        while (fgetws(line, 128, f)) {
            StatEntry e;
            if (swscanf_s(line, L"%d-%d-%d %d %d %d %d", &e.y, &e.m, &e.d, &e.sm, &e.bt, &e.bc, &e.bs) == 7)
                history.push_back(e);
        }
        fclose(f);
    }
    if (history.empty()
        || history.back().y != g_todayStats.year
        || history.back().m != g_todayStats.month
        || history.back().d != g_todayStats.day) {
        history.push_back({ g_todayStats.year, g_todayStats.month, g_todayStats.day, g_todayStats.screenMinutes, 0, 0, 0 });
    }
    if (history.size() > 7) history.erase(history.begin(), history.end() - 7);

    int maxMin = 60;
    for (const auto& h : history) if (h.sm > maxMin) maxMin = h.sm;
    maxMin = ((maxMin + 59) / 60) * 60;

    int chartLeft = S(60), chartRight = W - S(40);
    int chartBottom = H - S(80), chartTop = S(100);
    int chartHeight = chartBottom - chartTop, chartWidth = chartRight - chartLeft;

    Gdiplus::Pen gridPen(Argb(C::GRID), 1.0f); gridPen.SetDashStyle(Gdiplus::DashStyleDash);
    for (int i = 0; i <= 2; i++) {
        int gy = chartBottom - (chartHeight * i / 2);
        graphics.DrawLine(&gridPen, chartLeft, gy, chartRight, gy);
        WCHAR label[16]; wsprintfW(label, L"%d", maxMin * i / 2);
        DrawPxText(&graphics, label, (float)(chartLeft - S(36)), (float)(gy - S(8)), SF(11), C::TEXT_DIM, FALSE);
    }

    int count = (int)history.size();
    int colWidth = S(28);
    int spacing = (chartWidth - (colWidth * count)) / (count + 1);
    for (int i = 0; i < count; i++) {
        int colX = chartLeft + spacing + i * (colWidth + spacing);
        int colH = (int)(chartHeight * ((float)history[i].sm / maxMin));
        int colY = chartBottom - colH;
        if (colH > 0) {
            DWORD colColor = (history[i].m == g_todayStats.month && history[i].d == g_todayStats.day) ? C::O : C::O_LT;
            Gdiplus::SolidBrush barBrush(Argb(colColor));
            FillRoundRect(&graphics, &barBrush, colX, colY, colWidth, colH, S(4));
        }
        WCHAR valStr[16]; wsprintfW(valStr, L"%d", history[i].sm);
        DrawPxTextCenter(&graphics, valStr, colX + colWidth / 2, colY - S(14), SF(12), C::INK, TRUE);
        WCHAR dateStr[16]; wsprintfW(dateStr, L"%02d/%02d", history[i].m, history[i].d);
        DrawPxTextCenter(&graphics, dateStr, colX + colWidth / 2, chartBottom + S(16), SF(11), C::TEXT_DIM, FALSE);
    }
}
