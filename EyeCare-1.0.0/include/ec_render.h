// ============================================================================
//  ec_render.h - 渲染引擎：主题 / 绘制原语 / 字体缓存 / 双缓冲
// ============================================================================
#pragma once
#include "ec_config.h"

// 字体缓存
namespace FontCache {
    Gdiplus::Font* Get(float px, BOOL bold);
    void Destroy();
}

// DPI
void UpdateDpiScale(HWND hWnd);

// 双缓冲
void CreateBuffer(HDC screenDC, int w, int h, HBITMAP& hBmp, HDC& hDC, int& bw, int& bh);
void FreeBuffer(HBITMAP& hBmp, HDC& hDC, int& bw, int& bh);

// 文本
void DrawStyledText(Gdiplus::Graphics* g, const WCHAR* text, float x, float y, Typo::Role role, DWORD color, BOOL center = FALSE);
void DrawPxText(Gdiplus::Graphics* g, const WCHAR* text, float x, float y, float size, DWORD color, BOOL bold = FALSE);
void DrawPxTextCenter(Gdiplus::Graphics* g, const WCHAR* text, int cx, int cy, float size, DWORD color, BOOL bold = FALSE);

// 圆角与卡片
void BuildRoundRectPath(Gdiplus::GraphicsPath& path, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL w, Gdiplus::REAL h, Gdiplus::REAL r);
void FillRoundRect(Gdiplus::Graphics* g, Gdiplus::Brush* brush, int x, int y, int w, int h, int radius);
void DrawRoundBorder(Gdiplus::Graphics* g, int x, int y, int w, int h, int radius, DWORD borderColor, float penWidth = 1.0f);
void DrawRoundCard(Gdiplus::Graphics* g, int x, int y, int w, int h, int radius, Gdiplus::Brush* fillBrush, Gdiplus::Brush* shadowBrush = NULL);
void DrawPixelSmallBtn(Gdiplus::Graphics* g, int x, int y, int w, int h, const WCHAR* text, int hoverId, int myId);
void DrawPixelSwitch(Gdiplus::Graphics* g, int x, int y, int w, int h, BOOL isOn, DWORD onColor = C::SWITCH_ON);

// 主题装配（供 ec_app 初始化）
void InitTheme();
