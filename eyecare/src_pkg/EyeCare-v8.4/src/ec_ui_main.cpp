// ============================================================================
//  ec_ui_main.cpp - 主窗口：绘制 / 命中测试 / 消息过程
//  v8.0：移除蓝光过滤区块，窗口聚焦「用眼时间 + 定时休息」
// ============================================================================
#include "ec_ui.h"
#include "ec_core.h"
#include "ec_notify.h"
#include "ec_render.h"

// ---------------------------------------------------------------------------
//  集中式布局：绘制与命中测试共用，杜绝坐标漂移
// ---------------------------------------------------------------------------
static void PlaceRect(RECT& r, int x, int y, int w, int h) { r.left = x; r.top = y; r.right = x + w; r.bottom = y + h; }
static BOOL InRect(const RECT& r, int x, int y) { return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom; }

void ComputeLayout(int W, int H, LayoutRects& L) {
    (void)H;
    int M = S(MX);
    L.margin = M;
    L.cardW = W - M * 2;
    int headY = g_sections[SEC_HEADER].computedY;
    L.timeY = g_sections[SEC_TIME].computedY;
    L.timeH = g_sections[SEC_TIME].computedH;
    L.breakY = g_sections[SEC_BREAK].computedY;
    L.quickY = g_sections[SEC_QUICK].computedY;

    // 标题栏按钮：从右向左等距排列
    int btnY = headY + S(13), bw = S(30), bh = S(30);
    PlaceRect(L.btnClose,   W - M - S(30),          btnY, bw, bh);
    PlaceRect(L.btnMin,     W - M - S(30) - S(42),  btnY, bw, bh);
    PlaceRect(L.btnStats,   W - M - S(30) - S(84),  btnY, bw, bh);
    PlaceRect(L.btnLog,     W - M - S(30) - S(126), btnY, bw, bh);

    // 时间面板底部主按钮
    PlaceRect(L.btnReset, M + S(14), L.timeY + L.timeH - S(58), L.cardW - S(28), S(42));

    int innerM = M + S(6);
    PlaceRect(L.breakSwitch, innerM + S(130), L.breakY + S(5), S(SWITCH_W), S(SWITCH_H));

    int radioY = L.breakY + S(52);
    int radioW = (L.cardW - S(12)) / 2;
    PlaceRect(L.radioCustom, innerM, radioY, radioW, S(58));
    PlaceRect(L.radio2020, innerM + radioW + S(12), radioY, radioW, S(58));

    int rowY = radioY + S(68);
    int btnW = S(32), btnH = S(32);
    int c1 = innerM + S(100), c2 = innerM + S(186);
    int c4 = innerM + S(340), c5 = innerM + S(424);
    PlaceRect(L.hourDec, c1, rowY, btnW, btnH);
    PlaceRect(L.hourInc, c2, rowY, btnW, btnH);
    PlaceRect(L.minDec,  c4, rowY, btnW, btnH);
    PlaceRect(L.minInc,  c5, rowY, btnW, btnH);
    int restY = rowY + S(46);
    PlaceRect(L.restDec, c1, restY, btnW, btnH);
    PlaceRect(L.restInc, c2, restY, btnW, btnH);

    // 开关放在标签右侧，留出文字宽度，避免覆盖
    int quickX = M + S(108);
    PlaceRect(L.autoSwitch,  quickX, L.quickY + S(8), S(SWITCH_SM_W), S(SWITCH_SM_H));
    int rightX = M + L.cardW / 2 + S(108);
    PlaceRect(L.floatSwitch, rightX, L.quickY + S(8), S(SWITCH_SM_W), S(SWITCH_SM_H));
}

// ---------------------------------------------------------------------------
//  绘制：选项卡片
// ---------------------------------------------------------------------------
static void DrawRadioCard(Gdiplus::Graphics* g, const RECT& r, BOOL selected, BOOL enabled,
                          DWORD accentColor, DWORD selectedFillColor, const WCHAR* title, const WCHAR* desc) {
    int x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
    int rad = S(BTN_RADIUS);
    if (selected && enabled) {
        Gdiplus::SolidBrush fill(Argb(selectedFillColor)); FillRoundRect(g, &fill, x, y, w, h, rad);
        DrawRoundBorder(g, x, y, w, h, rad, accentColor, SF(1.5f));
    } else {
        Gdiplus::SolidBrush fill(Argb(C::SURFACE)); FillRoundRect(g, &fill, x, y, w, h, rad);
        DrawRoundBorder(g, x, y, w, h, rad, C::BORDER2, SF(1.0f));
    }
    int dotX = x + S(17), dotCY = y + h / 2, dotR = S(6);
    if (selected && enabled) {
        Gdiplus::SolidBrush dotBr(Argb(accentColor)); g->FillEllipse(&dotBr, dotX - dotR, dotCY - dotR, dotR * 2, dotR * 2);
    } else {
        Gdiplus::Pen dotPen(Argb(C::I3), SF(1.5f)); g->DrawEllipse(&dotPen, dotX - dotR, dotCY - dotR, dotR * 2, dotR * 2);
    }
    DWORD clrTitle = (selected && enabled) ? C::O2 : C::INK;
    DWORD clrDesc  = (selected && enabled) ? C::I2 : C::TEXT_DIM;
    DrawStyledText(g, title, (float)(dotX + S(16)), (float)(y + S(9)), Typo::LABEL, clrTitle);
    DrawStyledText(g, desc,  (float)(dotX + S(16)), (float)(y + S(31)), Typo::TINY, clrDesc);
}

// ---------------------------------------------------------------------------
//  主绘制
// ---------------------------------------------------------------------------
void DrawToBuffer(int W, int H) {
    if (!g_hBufferDC) return;
    Gdiplus::Graphics graphics(g_hBufferDC);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    LayoutRects L;
    ComputeLayout(W, H, L);
    int M = L.margin, cardW = L.cardW;
    g_theme->drawBackground(&graphics, W, H);

    // --- 标题栏 ---
    {
        int headY = g_sections[SEC_HEADER].computedY;
        DrawStyledText(&graphics, L"护眼助手", (float)(M + S(2)), (float)(headY + S(16)), Typo::APP_TITLE, C::INK);

        // 日志
        {
            const RECT& r = L.btnLog; BOOL hov = (g_hoverBtn == IDC_BTN_LOG);
            if (hov) { Gdiplus::SolidBrush hbg(Argb(C::O_BG)); FillRoundRect(&graphics, &hbg, r.left, r.top, r.right-r.left, r.bottom-r.top, S(BTN_RADIUS)); }
            Gdiplus::Pen p(Argb(hov ? C::O2 : C::I3), SF(1.5f));
            int bx = r.left, by = r.top;
            graphics.DrawRectangle(&p, bx + S(9), by + S(7), S(12), S(16));
            graphics.DrawLine(&p, bx + S(12), by + S(11), bx + S(18), by + S(11));
            graphics.DrawLine(&p, bx + S(12), by + S(15), bx + S(18), by + S(15));
            graphics.DrawLine(&p, bx + S(12), by + S(19), bx + S(18), by + S(19));
        }
        // 统计
        {
            const RECT& r = L.btnStats; BOOL hov = (g_hoverBtn == IDC_BTN_STATS);
            if (hov) { Gdiplus::SolidBrush hbg(Argb(C::O_BG)); FillRoundRect(&graphics, &hbg, r.left, r.top, r.right-r.left, r.bottom-r.top, S(BTN_RADIUS)); }
            Gdiplus::SolidBrush bar(Argb(hov ? C::O2 : C::I3));
            int bx = r.left, baseY = r.bottom - S(8);
            graphics.FillRectangle(&bar, bx + S(6), baseY - S(6), S(4), S(6));
            graphics.FillRectangle(&bar, bx + S(13), baseY - S(11), S(4), S(11));
            graphics.FillRectangle(&bar, bx + S(20), baseY - S(15), S(4), S(15));
        }
        // 最小化
        {
            const RECT& r = L.btnMin; BOOL hov = (g_hoverBtn == IDC_BTN_MINIMIZE);
            if (hov) { Gdiplus::SolidBrush hbg(Argb(C::O_BG)); FillRoundRect(&graphics, &hbg, r.left, r.top, r.right-r.left, r.bottom-r.top, S(BTN_RADIUS)); }
            Gdiplus::Pen p(Argb(hov ? C::O2 : C::I3), SF(2.0f));
            graphics.DrawLine(&p, (Gdiplus::REAL)(r.left + S(8)), (Gdiplus::REAL)(r.top + (r.bottom-r.top)/2),
                              (Gdiplus::REAL)(r.right - S(8)), (Gdiplus::REAL)(r.top + (r.bottom-r.top)/2));
        }
        // 关闭
        {
            const RECT& r = L.btnClose; BOOL hov = (g_hoverBtn == IDC_BTN_CLOSE);
            if (hov) { Gdiplus::SolidBrush hbg(Argb(C::CLOSE_RED)); FillRoundRect(&graphics, &hbg, r.left, r.top, r.right-r.left, r.bottom-r.top, S(BTN_RADIUS)); }
            Gdiplus::Pen p(Argb(hov ? 0xFFFFFFFF : C::I3), SF(2.0f));
            graphics.DrawLine(&p, (Gdiplus::REAL)(r.left + S(9)), (Gdiplus::REAL)(r.top + S(9)),
                              (Gdiplus::REAL)(r.right - S(9)), (Gdiplus::REAL)(r.bottom - S(9)));
            graphics.DrawLine(&p, (Gdiplus::REAL)(r.right - S(9)), (Gdiplus::REAL)(r.top + S(9)),
                              (Gdiplus::REAL)(r.left + S(9)), (Gdiplus::REAL)(r.bottom - S(9)));
        }
    }

    // --- 用眼时间面板（白卡）---
    {
        int panelY = L.timeY, TPH = L.timeH;
        g_theme->drawCard(&graphics, M, panelY, cardW, TPH, S(CARD_RADIUS));
        if (g_continuousMinutes >= 90) {
            DWORD urgent = (g_continuousMinutes >= 120) ? C::DANGER : C::WARN;
            DrawRoundBorder(&graphics, M, panelY, cardW, TPH, S(CARD_RADIUS), WithAlpha(urgent, 0xC0), SF(2.0f));
        }

        int labelY = panelY + S(22);
        DrawStyledText(&graphics, L"已使用时间", (float)(M + S(26)), (float)labelY, Typo::BODY, C::TEXT_DIM);

        // 左：已用时间（整串绘制，冒号不再被手动拉宽）
        int hours = g_screenMinutes / 60, mins = g_screenMinutes % 60;
        WCHAR leftStr[16]; wsprintfW(leftStr, L"%d:%02d", hours, mins);
        float leftFs = SF(40);
        Gdiplus::Font* lf = FontCache::Get(leftFs, FALSE);
        Gdiplus::Font lfStack(L"Microsoft YaHei", leftFs, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::Font* lfu = lf ? lf : &lfStack;
        Gdiplus::RectF lb; graphics.MeasureString(leftStr, -1, lfu, Gdiplus::PointF(0,0), &lb);
        int leftCx = M + cardW / 4;
        DrawPxText(&graphics, leftStr, (float)leftCx - lb.Width / 2.0f, (float)(panelY + S(42)), leftFs, C::INK, FALSE);
        DrawPxTextCenter(&graphics, L"小时 · 分钟", leftCx, panelY + S(98), SF(12), C::TEXT_DIM);

        // 分隔线
        int divX = M + cardW / 2;
        Gdiplus::Pen divPen(Argb(C::DIVIDER), SF(1.0f));
        graphics.DrawLine(&divPen, divX, panelY + S(26), divX, panelY + TPH - S(62));

        // 右：距下次休息
        int rightX = divX + S(26);
        DrawStyledText(&graphics, L"距下次休息", (float)rightX, (float)labelY, Typo::BODY, C::TEXT_DIM);
        int barX = rightX, barW = cardW / 2 - S(52);
        if (g_isIdle) {
            Gdiplus::SolidBrush pause(Argb(C::SAGE));
            int py = panelY + S(46);
            graphics.FillRectangle(&pause, rightX + S(6), py, S(4), S(20));
            graphics.FillRectangle(&pause, rightX + S(16), py, S(4), S(20));
            DrawStyledText(&graphics, L"空闲中", (float)(rightX + S(32)), (float)(panelY + S(44)), Typo::VALUE_NUM, C::SAGE);
        } else if (g_settings.enableBreak && g_nextBreakSec > 0) {
            DWORD cnt = C::O2;
            if (g_nextBreakSec <= 60) cnt = C::DANGER;
            else if (g_nextBreakSec <= 300) cnt = C::WARN;
            int nh = g_nextBreakSec / 3600, nm = (g_nextBreakSec % 3600) / 60, ns = g_nextBreakSec % 60;
            WCHAR rStr[24]; wsprintfW(rStr, L"%d:%02d:%02d", nh, nm, ns);
            float rFs = SF(34);
            Gdiplus::Font* rf = FontCache::Get(rFs, FALSE);
            Gdiplus::Font rfStack(L"Microsoft YaHei", rFs, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            Gdiplus::Font* rfu = rf ? rf : &rfStack;
            Gdiplus::RectF rb; graphics.MeasureString(rStr, -1, rfu, Gdiplus::PointF(0,0), &rb);
            DrawPxText(&graphics, rStr, (float)rightX, (float)(panelY + S(42)), rFs, cnt, FALSE);

            float prog = (float)(GetBreakIntervalSec() - g_nextBreakSec) / GetBreakIntervalSec();
            if (prog < 0) prog = 0;
            if (prog > 1) prog = 1;
            Gdiplus::SolidBrush barBg(Argb(C::TRACK_BG));
            FillRoundRect(&graphics, &barBg, barX, panelY + S(88), barW, S(6), S(3));
            if (prog > 0.001f) {
                Gdiplus::SolidBrush barFill(Argb(cnt));
                FillRoundRect(&graphics, &barFill, barX, panelY + S(88), (int)(barW * prog), S(6), S(3));
            }
        } else {
            DrawStyledText(&graphics, L"--:--:--", (float)rightX, (float)(panelY + S(44)), Typo::COUNTDOWN, C::TEXT_DARK);
            Gdiplus::SolidBrush barBg(Argb(C::TRACK_BG));
            FillRoundRect(&graphics, &barBg, barX, panelY + S(88), barW, S(6), S(3));
        }
        // 今日统计：进度条下方、主按钮上方，避免重叠
        WCHAR statsLine[32]; wsprintfW(statsLine, L"今日完成休息 %d / %d 次", g_todayStats.breakComplete, g_todayStats.breakTotal);
        DrawStyledText(&graphics, statsLine, (float)barX, (float)(panelY + S(96)), Typo::CAPTION, C::TEXT_DIM);

        // 主按钮：实心深绿
        {
            const RECT& r = L.btnReset; BOOL hov = (g_hoverBtn == IDC_BTN_RESET);
            int rad = S(BTN_RADIUS);
            Gdiplus::LinearGradientBrush bg(
                Gdiplus::Point(r.left, r.top), Gdiplus::Point(r.left, r.bottom),
                Argb(hov ? C::O2 : C::O), Argb(hov ? C::O3 : C::O2));
            FillRoundRect(&graphics, &bg, r.left, r.top, r.right-r.left, r.bottom-r.top, rad);
            DrawStyledText(&graphics, L"立即休息", (float)(r.left + (r.right-r.left)/2.0f), (float)(r.top + (r.bottom-r.top)/2.0f), Typo::BUTTON_TEXT, C::TEXT_ON_O, TRUE);
        }
    }
    if (g_continuousMinutes >= 90) {
        int warnY = L.timeY + L.timeH + S(2);
        DrawStyledText(&graphics, (g_continuousMinutes >= 120) ? L"连续用眼超过2小时！请立即休息" : L"连续用眼超过90分钟",
                       (float)W / 2.0f, (float)warnY, Typo::LABEL,
                       (g_continuousMinutes >= 120) ? C::DANGER : C::WARN, TRUE);
    }

    // --- 定时休息区块 ---
    {
        int secY = L.breakY; int innerM = M + S(6);
        Gdiplus::SolidBrush dot(Argb(C::SAGE));
        graphics.FillEllipse(&dot, innerM, secY + S(11), S(8), S(8));
        DrawStyledText(&graphics, L"定时休息", (float)(innerM + S(16)), (float)(secY + S(4)), Typo::SECTION_HEAD, C::INK);
        DrawPixelSwitch(&graphics, L.breakSwitch.left, L.breakSwitch.top,
                        L.breakSwitch.right-L.breakSwitch.left, L.breakSwitch.bottom-L.breakSwitch.top,
                        g_settings.enableBreak, C::SAGE);

        DrawRadioCard(&graphics, L.radioCustom, g_settings.breakPreset == 0, g_settings.enableBreak,
                      C::SAGE, C::SAGE_BG, L"自定义", L"手动设置休息时长");
        DrawRadioCard(&graphics, L.radio2020, g_settings.breakPreset == 1, g_settings.enableBreak,
                      C::SAGE, C::SAGE_BG, L"20-20-20", L"每20分钟休20秒");

        int divY = L.radioCustom.bottom + S(10);
        { Gdiplus::Pen p(Argb(C::DIVIDER), SF(1.0f)); graphics.DrawLine(&p, innerM, divY, W - M - S(6), divY); }
        int rowY = L.hourDec.top;

        if (g_settings.breakPreset == 0) {
            int btnW = S(32), btnH = S(32);
            DrawStyledText(&graphics, L"工作时长", (float)innerM, (float)(rowY + S(6)), Typo::BODY, C::TEXT_DIM);
            DrawPixelSmallBtn(&graphics, L.hourDec.left, rowY, btnW, btnH, L"-", g_hoverBtn, IDC_BTN_HOUR_DEC);
            WCHAR hVal[8]; wsprintfW(hVal, L"%d", g_settings.breakHours);
            DrawStyledText(&graphics, hVal, (float)(L.hourDec.right + S(14)), (float)(rowY + btnH/2.0f), Typo::VALUE_NUM, C::INK, TRUE);
            DrawPixelSmallBtn(&graphics, L.hourInc.left, rowY, btnW, btnH, L"+", g_hoverBtn, IDC_BTN_HOUR_INC);
            DrawStyledText(&graphics, L"小时", (float)(L.hourInc.right + S(8)), (float)(rowY + S(6)), Typo::TINY, C::TEXT_DIM);

            DrawPixelSmallBtn(&graphics, L.minDec.left, rowY, btnW, btnH, L"-", g_hoverBtn, IDC_BTN_MIN_DEC);
            WCHAR mVal[8]; wsprintfW(mVal, L"%d", g_settings.breakMinutes);
            DrawStyledText(&graphics, mVal, (float)(L.minDec.right + S(14)), (float)(rowY + btnH/2.0f), Typo::VALUE_NUM, C::INK, TRUE);
            DrawPixelSmallBtn(&graphics, L.minInc.left, rowY, btnW, btnH, L"+", g_hoverBtn, IDC_BTN_MIN_INC);
            DrawStyledText(&graphics, L"分钟", (float)(L.minInc.right + S(8)), (float)(rowY + S(6)), Typo::TINY, C::TEXT_DIM);

            int restY = L.restDec.top;
            DrawStyledText(&graphics, L"休息时长", (float)innerM, (float)(restY + S(6)), Typo::BODY, C::I2);
            DrawPixelSmallBtn(&graphics, L.restDec.left, restY, btnW, btnH, L"-", g_hoverBtn, IDC_BTN_REST_DEC);
            WCHAR rVal[16];
            if (g_settings.breakRestSec >= 60)
                wsprintfW(rVal, (g_settings.breakRestSec % 60 > 0) ? L"%d:%02d" : L"%d", g_settings.breakRestSec / 60, g_settings.breakRestSec % 60);
            else wsprintfW(rVal, L"%d", g_settings.breakRestSec);
            DrawStyledText(&graphics, rVal, (float)(L.restDec.right + S(14)), (float)(restY + btnH/2.0f), Typo::VALUE_NUM, C::INK, TRUE);
            DrawPixelSmallBtn(&graphics, L.restInc.left, restY, btnW, btnH, L"+", g_hoverBtn, IDC_BTN_REST_INC);
            DrawStyledText(&graphics, (g_settings.breakRestSec >= 60) ? L"分钟" : L"秒", (float)(L.restInc.right + S(8)), (float)(restY + S(6)), Typo::TINY, C::I2);
        } else {
            DrawStyledText(&graphics, L"每使用 20 分钟屏幕，休息 20 秒，远看 20 英尺", (float)innerM, (float)(rowY + S(6)), Typo::BODY, C::TEXT_DIM);
            DrawStyledText(&graphics, L"美国眼科学会推荐的经典护眼策略", (float)innerM, (float)(rowY + S(30)), Typo::TINY, C::TEXT_DARK);
        }
    }

    // --- 快捷设置行 ---
    {
        int rowY = L.quickY, rowH = g_sections[SEC_QUICK].computedH;
        Gdiplus::Pen p(Argb(C::DIVIDER), SF(1.0f));
        graphics.DrawLine(&p, M + cardW / 2, rowY + S(9), M + cardW / 2, rowY + rowH - S(9));
        DrawStyledText(&graphics, L"开机自启", (float)(M + S(16)), (float)(rowY + S(10)), Typo::BODY, C::I2);
        DrawPixelSwitch(&graphics, L.autoSwitch.left, L.autoSwitch.top,
                        L.autoSwitch.right-L.autoSwitch.left, L.autoSwitch.bottom-L.autoSwitch.top, g_settings.autoStart);
        DrawStyledText(&graphics, L"悬浮球", (float)(M + cardW/2 + S(16)), (float)(rowY + S(10)), Typo::BODY, C::I2);
        DrawPixelSwitch(&graphics, L.floatSwitch.left, L.floatSwitch.top,
                        L.floatSwitch.right-L.floatSwitch.left, L.floatSwitch.bottom-L.floatSwitch.top, g_settings.showFloatBall);
    }
}

void PaintDoubleBuffer(HWND hWnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hWnd, &ps);
    RECT rc; GetClientRect(hWnd, &rc); int W = rc.right - rc.left, H = rc.bottom - rc.top;
    if (!g_hBufferDC || g_bufW != W || g_bufH != H) CreateBuffer(hdc, W, H, g_hBufferBmp, g_hBufferDC, g_bufW, g_bufH);
    DrawToBuffer(W, H); BitBlt(hdc, 0, 0, W, H, g_hBufferDC, 0, 0, SRCCOPY);
    EndPaint(hWnd, &ps);
}

// ---------------------------------------------------------------------------
//  命中测试（v8.0：移除蓝光过滤/模式/滑块热区）
// ---------------------------------------------------------------------------
int HitTest(int mx, int my) {
    RECT rc; GetClientRect(g_hWndMain, &rc);
    LayoutRects L;
    ComputeLayout(rc.right, rc.bottom, L);

    if (InRect(L.btnClose, mx, my))   return IDC_BTN_CLOSE;
    if (InRect(L.btnMin, mx, my))     return IDC_BTN_MINIMIZE;
    if (InRect(L.btnStats, mx, my))   return IDC_BTN_STATS;
    if (InRect(L.btnLog, mx, my))     return IDC_BTN_LOG;
    if (InRect(L.btnReset, mx, my))   return IDC_BTN_RESET;
    if (InRect(L.breakSwitch, mx, my))return IDC_BTN_BREAK_SWITCH;
    if (InRect(L.radioCustom, mx, my))return IDC_BTN_PRESET_CUSTOM;
    if (InRect(L.radio2020, mx, my))  return IDC_BTN_PRESET_202020;
    if (g_settings.breakPreset == 0) {
        if (InRect(L.hourDec, mx, my)) return IDC_BTN_HOUR_DEC;
        if (InRect(L.hourInc, mx, my)) return IDC_BTN_HOUR_INC;
        if (InRect(L.minDec, mx, my))  return IDC_BTN_MIN_DEC;
        if (InRect(L.minInc, mx, my))  return IDC_BTN_MIN_INC;
        if (InRect(L.restDec, mx, my)) return IDC_BTN_REST_DEC;
        if (InRect(L.restInc, mx, my)) return IDC_BTN_REST_INC;
    }
    if (InRect(L.autoSwitch, mx, my)) return IDC_BTN_AUTOSTART_SWITCH;
    if (InRect(L.floatSwitch, mx, my))return IDC_BTN_FLOATBALL_SWITCH;

    // 标题栏空白处拖动
    if (my >= g_sections[SEC_HEADER].computedY && my < g_sections[SEC_HEADER].computedY + S(HEADER_H)) return -1;
    return 0;
}

// ---------------------------------------------------------------------------
//  主窗口消息过程
// ---------------------------------------------------------------------------
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        UpdateDpiScale(hWnd);
        g_sections[SEC_BREAK].baseHeight = (g_settings.breakPreset == 0) ? 216 : 180;
        RECT rc; GetClientRect(hWnd, &rc); BakeLayout(rc.bottom - rc.top);
        SetTimer(hWnd, TIMER_BREAK_CHECK, BREAK_CHECK_INTERVAL, NULL);
        SetTimer(hWnd, TIMER_SCREEN_TIME, SCREEN_TIME_INTERVAL, NULL);
        SetTimer(hWnd, TIMER_COUNTDOWN, COUNTDOWN_INTERVAL, NULL);
        g_lastBreakEnd = time(NULL); LoadTodayStats();
        WTSRegisterSessionNotification(hWnd, NOTIFY_FOR_THIS_SESSION);
        HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll");
        typedef HRESULT(WINAPI* PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
        FARPROC rawDwm = GetProcAddress(hDwm, "DwmSetWindowAttribute");
        PFN_DwmSetWindowAttribute pFn = reinterpret_cast<PFN_DwmSetWindowAttribute>(reinterpret_cast<void*>(rawDwm));
        if (pFn) {
            BOOL dark = FALSE; pFn(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
            int backdrop = 3; HRESULT hr = pFn(hWnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
            if (SUCCEEDED(hr)) g_useDwmAcrylic = TRUE;
        }
        return 0;
    }
    case WM_PAINT: PaintDoubleBuffer(hWnd); return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_DPICHANGED: {
        UpdateDpiScale(hWnd); FontCache::Destroy();
        // v8.2 加固：系统建议矩形先钳到工作区，避免跨屏拖动后窗口一部分跑出屏幕
        RECT suggested = *(RECT*)lParam;
        ClampRectToWorkArea(suggested, 8);
        SetWindowPos(hWnd, NULL, suggested.left, suggested.top,
                     suggested.right - suggested.left, suggested.bottom - suggested.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        RECT rc; GetClientRect(hWnd, &rc); BakeLayout(rc.bottom - rc.top); SetWindowRgn(hWnd, CreateRectRgn(0, 0, rc.right, rc.bottom), TRUE);
        FreeBuffer(g_hBufferBmp, g_hBufferDC, g_bufW, g_bufH);
        if (g_hWndFloat && IsWindow(g_hWndFloat)) { int sz = S(FLOAT_BALL_SIZE); RECT ballRc; GetWindowRect(g_hWndFloat, &ballRc); ClampRectToWorkArea(ballRc, 4); SetWindowPos(g_hWndFloat, NULL, ballRc.left, ballRc.top, sz, sz, SWP_NOZORDER | SWP_NOACTIVATE); g_floatBallPos.x = ballRc.left; g_floatBallPos.y = ballRc.top; FreeFloatDIB(); UpdateFloatBall(); }
        InvalidateRect(hWnd, NULL, FALSE); return 0;
    }
    case WM_DISPLAYCHANGE: {
        // v8.2 加固：显示器插拔 / 分辨率变化后，把主窗口拉回可见工作区
        RECT wr; GetWindowRect(hWnd, &wr);
        ClampRectToWorkArea(wr, 8);
        SetWindowPos(hWnd, NULL, wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        UpdateDpiScale(hWnd); FontCache::Destroy();
        RECT rc; GetClientRect(hWnd, &rc); BakeLayout(rc.bottom - rc.top);
        SetWindowRgn(hWnd, CreateRectRgn(0, 0, rc.right, rc.bottom), TRUE);
        FreeBuffer(g_hBufferBmp, g_hBufferDC, g_bufW, g_bufH);
        if (g_hWndFloat && IsWindow(g_hWndFloat)) { RECT b; GetWindowRect(g_hWndFloat, &b); ClampRectToWorkArea(b, 4); SetWindowPos(g_hWndFloat, NULL, b.left, b.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); g_floatBallPos.x = b.left; g_floatBallPos.y = b.top; }
        InvalidateRect(hWnd, NULL, FALSE); return 0;
    }
    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam); int hit = HitTest(mx, my);
        switch (hit) {
        case IDC_BTN_CLOSE: DestroyWindow(hWnd); break;
        case IDC_BTN_MINIMIZE: ShowWindow(hWnd, SW_MINIMIZE); break;
        case IDC_BTN_STATS: ShowStatsPopup(); break;
        case IDC_BTN_LOG:
            DebugLog::OpenLogFolder();
            ShowTrayBalloon(L"调试日志", L"日志位置已打开（%APPDATA%\\EyeCare\\debug.log）");
            break;
        case IDC_BTN_RESET: if (GetBreakRestSec() > 0) ShowBreakOverlay(); break;
        case IDC_BTN_BREAK_SWITCH: g_settings.enableBreak = !g_settings.enableBreak; if (g_settings.enableBreak) g_lastBreakEnd = time(NULL); SaveSettings(); UpdateCountdown(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_AUTOSTART_SWITCH: g_settings.autoStart = !g_settings.autoStart; SaveSettings(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_FLOATBALL_SWITCH:
            g_settings.showFloatBall = !g_settings.showFloatBall; g_floatBallVisible = g_settings.showFloatBall;
            if (g_settings.showFloatBall) ShowFloatBall(); else HideFloatBall();
            SaveSettings(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_PRESET_CUSTOM:
            g_settings.breakPreset = 0; g_sections[SEC_BREAK].baseHeight = 216;
            SaveSettings(); UpdateCountdown();
            { RECT rc; GetClientRect(hWnd, &rc); BakeLayout(rc.bottom - rc.top); }
            InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_PRESET_202020:
            g_settings.breakPreset = 1; g_sections[SEC_BREAK].baseHeight = 180;
            SaveSettings(); UpdateCountdown();
            { RECT rc; GetClientRect(hWnd, &rc); BakeLayout(rc.bottom - rc.top); }
            InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_HOUR_DEC: if (g_settings.breakHours > 0) { g_settings.breakHours--; if (g_settings.breakHours == 0 && g_settings.breakMinutes < 5) g_settings.breakMinutes = 5; SaveSettings(); UpdateCountdown(); } InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_HOUR_INC: if (g_settings.breakHours < 6) { g_settings.breakHours++; SaveSettings(); UpdateCountdown(); } InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_MIN_DEC: if (g_settings.breakMinutes >= 5) g_settings.breakMinutes -= 5; else if (g_settings.breakMinutes > 0) g_settings.breakMinutes = 0; if (g_settings.breakHours == 0 && g_settings.breakMinutes < 5) g_settings.breakMinutes = 5; SaveSettings(); UpdateCountdown(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_MIN_INC: if (g_settings.breakMinutes < 55) g_settings.breakMinutes += 5; SaveSettings(); UpdateCountdown(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_REST_DEC: g_settings.breakRestSec -= 5; if (g_settings.breakRestSec < 5) g_settings.breakRestSec = 5; SaveSettings(); InvalidateRect(hWnd, NULL, FALSE); break;
        case IDC_BTN_REST_INC: g_settings.breakRestSec += 5; if (g_settings.breakRestSec > 300) g_settings.breakRestSec = 300; SaveSettings(); InvalidateRect(hWnd, NULL, FALSE); break;
        case -1: SendMessageW(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0); break;
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam);
        int nh = HitTest(mx, my);
        if (nh != g_hoverBtn) {
            g_hoverBtn = nh;
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 }; TrackMouseEvent(&tme);
            InvalidateRect(hWnd, NULL, FALSE);
        }
        SetCursor(LoadCursorW(NULL, (nh == -1) ? MAKEINTRESOURCEW(32646) : (nh > 0) ? MAKEINTRESOURCEW(32649) : MAKEINTRESOURCEW(32512)));
        return 0;
    }
    case WM_MOUSELEAVE: g_hoverBtn = 0; InvalidateRect(hWnd, NULL, FALSE); return 0;
    case WM_LBUTTONUP: return 0;
    case WM_KEYDOWN:
        if (wParam == 'D' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) {
            DebugLog::OpenLogFolder();
            ShowTrayBalloon(L"调试日志", L"日志位置已打开（%APPDATA%\\EyeCare\\debug.log）");
            return 0;
        }
        return 0;
    case WM_TIMER: {
        if (wParam == TIMER_BREAK_CHECK) {
            if (g_settings.enableBreak && !g_hWndBreak && !g_isIdle && !g_isLocked && GetBreakIntervalSec() > 0) {
                if (difftime(time(NULL), g_lastBreakEnd) >= GetBreakIntervalSec()) {
                    EC_LOGF(L"BREAK_TRIGGER (TIMER_BREAK_CHECK): interval=%ds", GetBreakIntervalSec());
                    ShowBreakOverlay();
                }
            }
        } else if (wParam == TIMER_SCREEN_TIME) {
            if (!g_isIdle && !g_hWndBreak && !g_isLocked) {
                g_screenMinutes++;
                g_continuousMinutes++;
                g_todayStats.screenMinutes++;
                if (g_screenMinutes % 5 == 0) {
                    SaveStats();
                    EC_LOGF(L"TIMER_SCREEN_TIME: screen=%dmin continuous=%dmin stats saved", g_screenMinutes, g_continuousMinutes);
                }
            }
            UpdateTrayTooltip();
        } else if (wParam == TIMER_COUNTDOWN) {
            time_t nowTime = time(NULL);
            LASTINPUTINFO lii; memset(&lii, 0, sizeof(lii)); lii.cbSize = sizeof(lii);
            if (GetLastInputInfo(&lii)) {
                DWORD tickNow = GetTickCount();
                DWORD idleMs = tickNow - lii.dwTime;
                if (idleMs > 180000) {
                    if (!g_isIdle && !g_isLocked) {
                        g_isIdle = TRUE; g_idleStartTick = GetTickCount64();
                        EC_LOG(L"IDLE_ENTER: 用户空闲 (>3min 无输入)");
                    }
                } else {
                    if (g_isIdle && !g_isLocked) {
                        time_t idleSec = (time_t)((GetTickCount64() - g_idleStartTick) / 1000);
                        g_isIdle = FALSE; g_continuousMinutes = 0;
                        g_lastWarnBalloonMin = 0; g_warnedAt90Min = FALSE;
                        NotifyManager::ResetCycle();
                        g_lastBreakEnd += idleSec;
                        UpdateCountdown();
                        EC_LOGF(L"IDLE_RETURN: 空闲 %lld 秒，已补偿 last_break_end", (long long)idleSec);
                    }
                }
            }
            UpdateCountdown();
            if (g_nextBreakSec <= 0 && g_settings.enableBreak && !g_hWndBreak && !g_isIdle && !g_isLocked && GetBreakIntervalSec() > 0) {
                EC_LOGF(L"BREAK_TRIGGER: next_break_sec=%d interval=%d", g_nextBreakSec, GetBreakIntervalSec());
                ShowBreakOverlay();
            }
            if (g_continuousMinutes == 90 && !g_warnedAt90Min && !g_isIdle && !g_isLocked && !g_hWndBreak) {
                g_warnedAt90Min = TRUE;
                if (NotifyManager::Fire(NotifyManager::KEY_WARN_90MIN, L"连续用眼提醒", L"连续用眼超过90分钟，请注意休息", nowTime))
                    EC_LOG(L"NOTIFY: 90min 警告已弹出");
            }
            if (g_continuousMinutes >= 120 && !g_isIdle && !g_isLocked && !g_hWndBreak) {
                if (NotifyManager::Fire(NotifyManager::KEY_WARN_120MIN_PLUS, L"连续用眼提醒", L"连续用眼超过2小时！请立即休息", nowTime)) {
                    g_lastWarnBalloonMin = g_continuousMinutes;
                    EC_LOGF(L"NOTIFY: 120min+ 警告已弹出 (continuous=%d)", g_continuousMinutes);
                }
            }
        }
        InvalidateRect(hWnd, NULL, FALSE); return 0;
    }
    case WM_TRAYICON:
        if (LOWORD(lParam) == WM_RBUTTONUP) {
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING | (g_settings.enableBreak ? MF_CHECKED : MF_UNCHECKED), IDM_TOGGLE_BREAK, L"休息提醒");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, IDM_SHOW, L"显示主窗口");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"退出");
            POINT pt; GetCursorPos(&pt); SetForegroundWindow(hWnd); TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL); DestroyMenu(hMenu);
        } else if (LOWORD(lParam) == WM_LBUTTONDBLCLK) { ShowWindow(hWnd, SW_SHOW); SetForegroundWindow(hWnd); }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_TOGGLE_BREAK: g_settings.enableBreak = !g_settings.enableBreak; if (g_settings.enableBreak) g_lastBreakEnd = time(NULL); SaveSettings(); UpdateCountdown(); InvalidateRect(hWnd, NULL, FALSE); return 0;
        case IDM_SHOW: ShowWindow(hWnd, SW_SHOW); SetForegroundWindow(hWnd); return 0;
        case IDM_EXIT: DestroyWindow(hWnd); return 0;
        }
        break;
    case WM_WTSSESSION_CHANGE:
        if (wParam == WTS_SESSION_LOCK && !g_isLocked) {
            g_isLocked = TRUE;
            if (!g_isIdle) { g_isIdle = TRUE; g_idleStartTick = GetTickCount64(); }
            EC_LOG(L"SESSION_LOCK: 系统锁屏");
        } else if (wParam == WTS_SESSION_UNLOCK && g_isLocked) {
            time_t lockedSec = (time_t)((GetTickCount64() - g_idleStartTick) / 1000);
            g_isLocked = FALSE; g_isIdle = FALSE; g_continuousMinutes = 0;
            g_lastWarnBalloonMin = 0; g_warnedAt90Min = FALSE;
            NotifyManager::ResetCycle();
            g_lastBreakEnd += lockedSec; UpdateCountdown();
            EC_LOGF(L"SESSION_UNLOCK: 系统解锁 (补偿 %lld 秒)", (long long)lockedSec);
            if (g_hWndMain) InvalidateRect(g_hWndMain, NULL, FALSE);
        }
        return 0;
    case WM_QUERYENDSESSION: SaveStats(); CloseBreakOverlay(); return TRUE;   // v8.0: 不再需要 RemoveFilter
    case WM_CLOSE: ShowWindow(hWnd, SW_HIDE); return 0;
    case WM_DESTROY:
        SaveStats(); PruneOldStats(); CloseStatsPopup(); HideFloatBall(); CloseBreakOverlay(); RemoveTrayIcon(); WTSUnRegisterSessionNotification(hWnd);
        if (g_hMutex) { CloseHandle(g_hMutex); g_hMutex = NULL; }
        FreeBuffer(g_hBufferBmp, g_hBufferDC, g_bufW, g_bufH);
        KillTimer(hWnd, TIMER_BREAK_CHECK); KillTimer(hWnd, TIMER_SCREEN_TIME); KillTimer(hWnd, TIMER_COUNTDOWN);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
