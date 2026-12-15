// ============================================================================
//  ec_render.cpp - 渲染引擎：字体缓存 / DPI / 双缓冲 / 绘制原语 / 主题
// ============================================================================
#include "ec_render.h"

// ---------------------------------------------------------------------------
//  FontCache：避免重复创建 GDI+ 字体（系统字体表锁竞争）
// ---------------------------------------------------------------------------
namespace FontCache {
    struct Entry { float px; BOOL bold; Gdiplus::Font* font; };
    static const int MAX_FONTS = 32;
    static Entry  pool[MAX_FONTS];
    static int    count = 0;

    Gdiplus::Font* Get(float px, BOOL bold) {
        for (int i = 0; i < count; i++)
            if (pool[i].px == px && pool[i].bold == bold) return pool[i].font;
        if (count >= MAX_FONTS) return nullptr;
        Gdiplus::Font* f = new Gdiplus::Font(L"Microsoft YaHei", px,
            bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        if (!f) return nullptr;
        pool[count].px = px; pool[count].bold = bold; pool[count].font = f;
        count++;
        return f;
    }

    void Destroy() {
        for (int i = 0; i < count; i++) { delete pool[i].font; pool[i].font = nullptr; }
        count = 0;
    }
}

// ---------------------------------------------------------------------------
//  DPI
// ---------------------------------------------------------------------------
void UpdateDpiScale(HWND hWnd) {
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    typedef UINT(WINAPI* PFN_GetDpiForWindow)(HWND);
    FARPROC raw = GetProcAddress(hUser32, "GetDpiForWindow");
    PFN_GetDpiForWindow pFn = reinterpret_cast<PFN_GetDpiForWindow>(reinterpret_cast<void*>(raw));
    if (pFn) {
        g_dpiScale = pFn(hWnd) / 96.0f;
    } else {
        HDC hDC = GetDC(hWnd);
        g_dpiScale = GetDeviceCaps(hDC, LOGPIXELSX) / 96.0f;
        ReleaseDC(hWnd, hDC);
    }
    if (g_dpiScale < 1.0f) g_dpiScale = 1.0f;
}

// ---------------------------------------------------------------------------
//  多显示器 / 屏幕自适应（v8.2 加固）
// ---------------------------------------------------------------------------
float GetDpiScaleForPoint(POINT pt) {
    // 优先 GetDpiForMonitor（Win8.1+，返回该显示器的有效 DPI）
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (hMon) {
        HMODULE hShcore = LoadLibraryW(L"shcore.dll");
        if (hShcore) {
            typedef HRESULT(WINAPI* PFN_GetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);
            FARPROC raw = GetProcAddress(hShcore, "GetDpiForMonitor");
            PFN_GetDpiForMonitor pFn = reinterpret_cast<PFN_GetDpiForMonitor>(reinterpret_cast<void*>(raw));
            if (pFn) {
                UINT dpiX = 96, dpiY = 96;
                // MDT_EFFECTIVE_DPI = 0
                if (SUCCEEDED(pFn(hMon, 0, &dpiX, &dpiY)) && dpiX > 0) {
                    FreeLibrary(hShcore);
                    float s = dpiX / 96.0f;
                    return s < 1.0f ? 1.0f : s;
                }
            }
            FreeLibrary(hShcore);
        }
    }
    // fallback：系统主 DC 的 DPI
    HDC hdc = GetDC(NULL);
    int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(NULL, hdc);
    float s = (float)dpi / 96.0f;
    return s < 1.0f ? 1.0f : s;
}

void ClampRectToWorkArea(RECT& rc, int margin) {
    HMONITOR hMon = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
    if (!hMon) return;
    MONITORINFO mi; memset(&mi, 0, sizeof(mi)); mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) return;
    RECT work = mi.rcWork;                       // 工作区：已排除任务栏
    int m = S(margin);
    work.left += m; work.top += m; work.right -= m; work.bottom -= m;
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    int maxW = work.right - work.left, maxH = work.bottom - work.top;
    if (maxW < 1 || maxH < 1) return;
    if (w > maxW) w = maxW;
    if (h > maxH) h = maxH;
    // 先钳尺寸，再钳位置：保证整窗落在工作区内
    int x = rc.left, y = rc.top;
    if (x < work.left) x = work.left;
    if (y < work.top) y = work.top;
    if (x + w > work.right) x = work.right - w;
    if (y + h > work.bottom) y = work.bottom - h;
    rc.left = x; rc.top = y; rc.right = x + w; rc.bottom = y + h;
}

// ---------------------------------------------------------------------------
//  双缓冲
// ---------------------------------------------------------------------------
void CreateBuffer(HDC screenDC, int w, int h, HBITMAP& hBmp, HDC& hDC, int& bw, int& bh) {
    if (hBmp) { DeleteObject(hBmp); hBmp = NULL; }
    if (hDC)  { DeleteDC(hDC);      hDC  = NULL; }
    hDC  = CreateCompatibleDC(screenDC);
    hBmp = CreateCompatibleBitmap(screenDC, w, h);
    if (!hBmp || !hDC) {
        if (hBmp) { DeleteObject(hBmp); hBmp = NULL; }
        if (hDC)  { DeleteDC(hDC);      hDC  = NULL; }
        bw = 0; bh = 0; return;
    }
    SelectObject(hDC, hBmp);
    bw = w; bh = h;
}

void FreeBuffer(HBITMAP& hBmp, HDC& hDC, int& bw, int& bh) {
    if (hBmp) { DeleteObject(hBmp); hBmp = NULL; }
    if (hDC)  { DeleteDC(hDC);      hDC  = NULL; }
    bw = 0; bh = 0;
}

// ---------------------------------------------------------------------------
//  文本
// ---------------------------------------------------------------------------
void DrawStyledText(Gdiplus::Graphics* g, const WCHAR* text, float x, float y, Typo::Role role, DWORD color, BOOL center) {
    const auto& cfg = Typo::CFG[role]; int px = S(cfg.baseSize); if (px < 1) px = 1;
    Gdiplus::Font* pFont = FontCache::Get((float)px, cfg.bold);
    Gdiplus::Font stackFont(L"Microsoft YaHei", (float)px, cfg.bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font* useFont = pFont ? pFont : &stackFont;
    Gdiplus::SolidBrush brush(Argb(color));
    Gdiplus::TextRenderingHint prev = g->GetTextRenderingHint();
    g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    if (center) {
        Gdiplus::RectF box; g->MeasureString(text, -1, useFont, Gdiplus::PointF(0, 0), &box);
        g->DrawString(text, -1, useFont, Gdiplus::PointF(x - box.Width / 2.0f, y - box.Height / 2.0f), &brush);
    } else {
        g->DrawString(text, -1, useFont, Gdiplus::PointF(x, y), &brush);
    }
    g->SetTextRenderingHint(prev);
}

void DrawPxText(Gdiplus::Graphics* g, const WCHAR* text, float x, float y, float size, DWORD color, BOOL bold) {
    Gdiplus::Font* pFont = FontCache::Get(size, bold);
    Gdiplus::Font stackFont(L"Microsoft YaHei", size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font* useFont = pFont ? pFont : &stackFont;
    Gdiplus::SolidBrush brush(Argb(color));
    Gdiplus::TextRenderingHint prev = g->GetTextRenderingHint();
    g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g->DrawString(text, -1, useFont, Gdiplus::PointF(x, y), &brush);
    g->SetTextRenderingHint(prev);
}

void DrawPxTextCenter(Gdiplus::Graphics* g, const WCHAR* text, int cx, int cy, float size, DWORD color, BOOL bold) {
    Gdiplus::Font* pFont = FontCache::Get(size, bold);
    Gdiplus::Font stackFont(L"Microsoft YaHei", size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font* useFont = pFont ? pFont : &stackFont;
    Gdiplus::SolidBrush brush(Argb(color));
    Gdiplus::TextRenderingHint prev = g->GetTextRenderingHint();
    g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    Gdiplus::RectF box;
    g->MeasureString(text, -1, useFont, Gdiplus::PointF(0, 0), &box);
    g->DrawString(text, -1, useFont, Gdiplus::PointF((float)(cx - box.Width / 2), (float)(cy - box.Height / 2)), &brush);
    g->SetTextRenderingHint(prev);
}

// ---------------------------------------------------------------------------
//  圆角与卡片原语
// ---------------------------------------------------------------------------
void BuildRoundRectPath(Gdiplus::GraphicsPath& path, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL w, Gdiplus::REAL h, Gdiplus::REAL r) {
    Gdiplus::REAL d = r * 2;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void FillRoundRect(Gdiplus::Graphics* g, Gdiplus::Brush* brush, int x, int y, int w, int h, int radius) {
    Gdiplus::GraphicsPath path;
    BuildRoundRectPath(path, (Gdiplus::REAL)x, (Gdiplus::REAL)y, (Gdiplus::REAL)w, (Gdiplus::REAL)h, (Gdiplus::REAL)radius);
    g->FillPath(brush, &path);
}

void DrawRoundBorder(Gdiplus::Graphics* g, int x, int y, int w, int h, int radius, DWORD borderColor, float penWidth) {
    Gdiplus::GraphicsPath path;
    BuildRoundRectPath(path, (Gdiplus::REAL)x, (Gdiplus::REAL)y, (Gdiplus::REAL)w, (Gdiplus::REAL)h, (Gdiplus::REAL)radius);
    Gdiplus::Pen pen(Argb(borderColor), penWidth);
    g->DrawPath(&pen, &path);
}

void DrawRoundCard(Gdiplus::Graphics* g, int x, int y, int w, int h, int radius, Gdiplus::Brush* fillBrush, Gdiplus::Brush* shadowBrush) {
    if (shadowBrush) FillRoundRect(g, shadowBrush, x + 2, y + 4, w, h, radius);
    FillRoundRect(g, fillBrush, x, y, w, h, radius);
}

void DrawPixelSmallBtn(Gdiplus::Graphics* g, int x, int y, int w, int h, const WCHAR* text, int hoverId, int myId) {
    BOOL hovered = (hoverId == myId); int r = S(BTN_RADIUS);
    Gdiplus::SolidBrush bg(Argb(hovered ? C::O_BG : C::SURFACE));
    FillRoundRect(g, &bg, x, y, w, h, r);
    DrawRoundBorder(g, x, y, w, h, r, hovered ? C::O2 : C::BORDER2, 1.0f);
    DrawStyledText(g, text, (float)x + w / 2.0f, (float)y + h / 2.0f, Typo::BUTTON_TEXT, hovered ? C::O2 : C::I2, TRUE);
}

void DrawPixelSwitch(Gdiplus::Graphics* g, int x, int y, int w, int h, BOOL isOn, DWORD onColor) {
    int r = h / 2;
    Gdiplus::SolidBrush track(Argb(isOn ? onColor : C::SWITCH_OFF));
    FillRoundRect(g, &track, x, y, w, h, r);
    int knobDiam = h - 4;
    int knobX = isOn ? (x + w - knobDiam - 2) : (x + 2);
    Gdiplus::SolidBrush knob(Argb(C::SWITCH_KNOB));
    g->FillEllipse(&knob, knobX, y + 2, knobDiam, knobDiam);
}

// ---------------------------------------------------------------------------
//  主题（Sage Clarity：静态暖灰绿厚底 + 双层绿灰阴影 + 清晰边框）
//  v8.2 设计铁律：全程静态、零光晕、零呼吸。已彻底移除旧版两颗 orb 发光球
//  （其中 orbSage=0x2088CCAA 即参考稿要求去除的"蓝光"光斑）。
// ---------------------------------------------------------------------------
static void DrawGlassCardImpl(Gdiplus::Graphics* g, int x, int y, int w, int h, int r) {
    // 单层柔和阴影：轻微下沉，不压屏
    Gdiplus::SolidBrush shadow(Argb(C::SHADOW_NEAR));
    FillRoundRect(g, &shadow, x + 2, y + 4, w, h, r);
    Gdiplus::LinearGradientBrush cardFill(
        Gdiplus::Point(0, y), Gdiplus::Point(0, y + h),
        Argb(C::CARD_TOP), Argb(C::CARD_BOTTOM));
    FillRoundRect(g, &cardFill, x, y, w, h, r);
    DrawRoundBorder(g, x, y, w, h, r, C::BORDER, SF(1.0f));
}

static void DrawGlassAccentCardImpl(Gdiplus::Graphics* g, int x, int y, int w, int h, int r, DWORD fillColor, DWORD borderColor) {
    Gdiplus::SolidBrush shadow(Argb(C::SHADOW_NEAR));
    FillRoundRect(g, &shadow, x + 2, y + 4, w, h, r);
    Gdiplus::SolidBrush fill(Argb(fillColor)); FillRoundRect(g, &fill, x, y, w, h, r);
    DrawRoundBorder(g, x, y, w, h, r, borderColor, SF(1.0f));
}

static void DrawGlassBgImpl(Gdiplus::Graphics* g, int W, int H) {
    // 静态暖灰绿垂直渐变厚底：#D7E1D6 → #C6D4C7（零光晕 / 零动画）
    Gdiplus::LinearGradientBrush bgGrad(
        Gdiplus::Point(0, 0), Gdiplus::Point(0, H),
        Argb(g_theme->bgTop), Argb(g_theme->bgBottom));
    g->FillRectangle(&bgGrad, 0, 0, W, H);
}

static Theme glassTheme = {
    0xFFF3F7F2, 0xFFF3F7F2, 0xFFE8F0E7, 0xFFFFFFFF, 0x141A2E22, 0xFFE3EBE2, 0x141A2E22, 0xFFE3EBE2,
    DrawGlassCardImpl, DrawGlassAccentCardImpl, DrawGlassBgImpl
};

void InitTheme() { g_theme = &glassTheme; }
