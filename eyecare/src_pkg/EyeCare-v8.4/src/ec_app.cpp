// ============================================================================
//  ec_app.cpp - 应用入口：单实例 / 窗口注册 / 消息循环
//  v8.0：移除蓝光过滤，故不再需要 gamma 崩溃恢复过滤器
// ============================================================================
#include "ec_config.h"
#include "ec_core.h"
#include "ec_notify.h"
#include "ec_render.h"
#include "ec_ui.h"

static const WCHAR* MAIN_WND_CLASS = L"EyeCareMain";
static const WCHAR* BREAK_WND_CLASS = L"EyeCareBreakOverlay";
static const WCHAR* STATS_WND_CLASS = L"EyeCareStatsPopup";
static const WCHAR* FLOAT_WND_CLASS = L"EyeCareFloatBall";

static BOOL IsAlreadyRunning() {
    g_hMutex = CreateMutexW(NULL, TRUE, L"EyeCare_SingleInstance_8F3A2D");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hwndExisting = FindWindowW(MAIN_WND_CLASS, NULL);
        if (hwndExisting) { ShowWindow(hwndExisting, SW_SHOW); SetForegroundWindow(hwndExisting); }
        CloseHandle(g_hMutex); g_hMutex = NULL; return TRUE;
    }
    return FALSE;
}

// v8.4: 运行时声明 Per-Monitor DPI V2 感知（替代 manifest，避免 MinGW 多重 manifest 冲突）
static void EnableDpiAwareness() {
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (!hUser32) return;
    typedef BOOL (WINAPI* PFN_SetCtx)(void*);
    FARPROC raw = GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
    if (raw) {
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = ((DPI_AWARENESS_CONTEXT)-4)
        PFN_SetCtx pFn = reinterpret_cast<PFN_SetCtx>(reinterpret_cast<void*>(raw));
        pFn(reinterpret_cast<void*>(static_cast<intptr_t>(-4)));
        return;
    }
    HMODULE hShcore = LoadLibraryW(L"shcore.dll");
    if (hShcore) {
        typedef HRESULT (WINAPI* PFN_SetAware)(int);
        FARPROC r2 = GetProcAddress(hShcore, "SetProcessDpiAwareness");
        if (r2) reinterpret_cast<PFN_SetAware>(reinterpret_cast<void*>(r2))(2); // PROCESS_PER_MONITOR_DPI_AWARE
        FreeLibrary(hShcore);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    EnableDpiAwareness();
    if (IsAlreadyRunning()) return 0;
    g_hInst = hInstance;
    GetModuleFileNameW(NULL, g_exePath, MAX_PATH);

    DebugLog::Init();
    DebugLog::PruneOldLog();
    EC_LOG(L"=== EyeCare v8.4 Morning Mist 启动 ===");
    EC_LOGF(L"日志文件: %s", DebugLog::GetLogPath());

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, NULL);
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES | ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&icc);

    LoadSettings();
    EC_LOGF(L"Settings loaded: break=%d preset=%d %dh%dm rest=%ds autostart=%d float=%d",
            g_settings.enableBreak, g_settings.breakPreset, g_settings.breakHours,
            g_settings.breakMinutes, g_settings.breakRestSec, g_settings.autoStart, g_settings.showFloatBall);
    g_sections[SEC_BREAK].baseHeight = (g_settings.breakPreset == 0) ? 216 : 180;
    InitTheme();

    WNDCLASSW wc = {}; wc.lpfnWndProc = MainWndProc; wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP)); wc.lpszClassName = MAIN_WND_CLASS;
    RegisterClassW(&wc);

    WNDCLASSW bw = {}; bw.lpfnWndProc = BreakOverlayProc; bw.hInstance = hInstance; bw.lpszClassName = BREAK_WND_CLASS;
    RegisterClassW(&bw);

    WNDCLASSW sw = {}; sw.lpfnWndProc = StatsPopupProc; sw.hInstance = hInstance; sw.style = CS_DROPSHADOW; sw.lpszClassName = STATS_WND_CLASS;
    RegisterClassW(&sw);

    WNDCLASSW fw = {}; fw.lpfnWndProc = FloatBallProc; fw.hInstance = hInstance;
    fw.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32649)); fw.lpszClassName = FLOAT_WND_CLASS;
    RegisterClassW(&fw);

    // v8.2 加固：用"窗口将落在的显示器"的 DPI，而非固定主屏 DPI
    int screenW = GetSystemMetrics(SM_CXSCREEN), screenH = GetSystemMetrics(SM_CYSCREEN);
    POINT centerPt = { screenW / 2, screenH / 2 };
    g_dpiScale = GetDpiScaleForPoint(centerPt);

    // v8.4 修复：初始化时 GetDpiScaleForPoint 可能因虚拟坐标拿到 1.0，
    // 但窗口实际落在 125% 显示器上，WM_CREATE 里 UpdateDpiScale 会变成 1.25。
    // 先按 1.0 建窗，WM_CREATE 拿到真实 DPI 后会同步重算窗口尺寸（见 MainWndProc）。
    int winW = BW, winH = BH;
    RECT winRect = { centerPt.x - winW / 2, centerPt.y - winH / 2,
                     centerPt.x - winW / 2 + winW, centerPt.y - winH / 2 + winH };
    ClampRectToWorkArea(winRect, 8);
    winW = winRect.right - winRect.left;
    winH = winRect.bottom - winRect.top;
    g_hWndMain = CreateWindowExW(0, MAIN_WND_CLASS, L"护眼助手", WS_POPUP | WS_MINIMIZEBOX,
                                 winRect.left, winRect.top, winW, winH,
                                 NULL, NULL, hInstance, NULL);
    if (!g_hWndMain) { Gdiplus::GdiplusShutdown(g_gdiplusToken); return 1; }

    // v8.4：WM_CREATE 已按真实 DPI 更新 g_dpiScale，这里同步物理窗口尺寸与裁剪区
    {
        int physW = S(BW), physH = S(BH);
        RECT wr; GetWindowRect(g_hWndMain, &wr);
        int cx = (wr.left + wr.right) / 2, cy = (wr.top + wr.bottom) / 2;
        RECT target = { cx - physW / 2, cy - physH / 2, cx - physW / 2 + physW, cy - physH / 2 + physH };
        ClampRectToWorkArea(target, 8);
        SetWindowPos(g_hWndMain, NULL, target.left, target.top,
                     target.right - target.left, target.bottom - target.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        winW = target.right - target.left;
        winH = target.bottom - target.top;
    }

    SetWindowRgn(g_hWndMain, CreateRectRgn(0, 0, winW, winH), TRUE);
    InitTrayIcon();
    if (g_settings.autoStart && !CheckAutoStart()) SetAutoStart(TRUE);
    UpdateCountdown();
    ShowWindow(g_hWndMain, nCmdShow);
    UpdateWindow(g_hWndMain);

    g_floatBallVisible = g_settings.showFloatBall;
    if (g_settings.showFloatBall) ShowFloatBall();
    ShowTrayBalloon(L"护眼助手", L"已启动");

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

    FontCache::Destroy();
    Gdiplus::GdiplusShutdown(g_gdiplusToken);
    return (int)msg.wParam;
}
