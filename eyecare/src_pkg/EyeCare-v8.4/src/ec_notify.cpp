// ============================================================================
//  ec_notify.cpp - 通知去重 / 调试日志 / 托盘
//  防回归机制 #2（NotifyManager）+ #5（DebugLog）
// ============================================================================
#include "ec_notify.h"

// ---------------------------------------------------------------------------
//  NotifyManager
// ---------------------------------------------------------------------------
namespace NotifyManager {
    static const NotifyConfig CFG[KEY_COUNT] = {
        /* KEY_WARN_90MIN       */ { MODE_ONCE_PER_CYCLE, 0 },
        /* KEY_WARN_120MIN_PLUS */ { MODE_THROTTLE_N_MIN, 10 },
        /* KEY_BREAK_DONE       */ { MODE_ALWAYS,         0 },
        /* KEY_APP_START        */ { MODE_ALWAYS,         0 },
    };
    static BOOL   g_fired[KEY_COUNT] = {};
    static time_t g_lastFiredTick[KEY_COUNT] = {};

    void ResetCycle() {
        for (int i = 0; i < KEY_COUNT; i++)
            if (CFG[i].mode == MODE_ONCE_PER_CYCLE) g_fired[i] = FALSE;
    }

    BOOL ShouldFire(NotifyKey key, time_t now) {
        const NotifyConfig& cfg = CFG[key];
        switch (cfg.mode) {
        case MODE_ONCE_PER_CYCLE:
            if (g_fired[key]) return FALSE;
            g_fired[key] = TRUE;
            return TRUE;
        case MODE_THROTTLE_N_MIN:
            if (g_lastFiredTick[key] > 0 && difftime(now, g_lastFiredTick[key]) < cfg.throttleMinutes * 60)
                return FALSE;
            g_lastFiredTick[key] = now;
            return TRUE;
        case MODE_ALWAYS:
        default:
            return TRUE;
        }
    }

    BOOL Fire(NotifyKey key, const WCHAR* title, const WCHAR* msg, time_t now) {
        if (!ShouldFire(key, now)) return FALSE;
        ::ShowTrayBalloon(title, msg);
        return TRUE;
    }
}

// ---------------------------------------------------------------------------
//  DebugLog
// ---------------------------------------------------------------------------
namespace DebugLog {
    static BOOL  g_enabled    = TRUE;
    static WCHAR g_logPath[MAX_PATH] = {};
    static WCHAR g_logFolder[MAX_PATH] = {};
    static CRITICAL_SECTION g_cs;
    static BOOL  g_csInited   = FALSE;

    static void InitPath() {
        if (g_logPath[0]) return;
        WCHAR appData[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
            StringCchPrintfW(g_logFolder, MAX_PATH, L"%s\\EyeCare", appData);
            CreateDirectoryW(g_logFolder, NULL);
            StringCchPrintfW(g_logPath, MAX_PATH, L"%s\\debug.log", g_logFolder);
        }
    }

    void Init() {
        if (g_csInited) return;
        InitializeCriticalSection(&g_cs);
        g_csInited = TRUE;
        InitPath();
    }

    BOOL IsEnabled() { return g_enabled; }
    const WCHAR* GetLogPath() { return g_logPath; }

    void OpenLogFolder() {
        Init();
        if (g_logPath[0] == L'\0') return;
        WCHAR cmd[MAX_PATH * 2];
        StringCchPrintfW(cmd, MAX_PATH * 2, L"/select,\"%s\"", g_logPath);
        ShellExecuteW(NULL, L"open", L"explorer.exe", cmd, NULL, SW_SHOWNORMAL);
    }

    void Write(const WCHAR* msg) {
        if (!g_enabled || !g_csInited || g_logPath[0] == L'\0') return;
        EnterCriticalSection(&g_cs);
        FILE* f = NULL;
        _wfopen_s(&f, g_logPath, L"a");
        if (f) {
            time_t now = time(NULL);
            struct tm tmNow; SafeLocalTime(now, &tmNow);
            fwprintf_s(f, L"[%04d-%02d-%02d %02d:%02d:%02d] %s\n",
                       tmNow.tm_year + 1900, tmNow.tm_mon + 1, tmNow.tm_mday,
                       tmNow.tm_hour, tmNow.tm_min, tmNow.tm_sec, msg);
            fclose(f);
        }
        LeaveCriticalSection(&g_cs);
    }

    void Toggle() {
        g_enabled = !g_enabled;
        if (g_enabled) { Init(); Write(L"=== Debug log ENABLED ==="); }
    }

    void PruneOldLog() {
        if (g_logPath[0] == L'\0') return;
        FILE* f = NULL; _wfopen_s(&f, g_logPath, L"r");
        if (!f) return;
        std::vector<std::wstring> lines;
        WCHAR line[512];
        time_t cutoff = time(NULL) - 7 * 24 * 3600;
        struct tm tmCutoff; SafeLocalTime(cutoff, &tmCutoff);
        int cutoffVal = (tmCutoff.tm_year + 1900) * 10000 + (tmCutoff.tm_mon + 1) * 100 + tmCutoff.tm_mday;
        while (fgetws(line, 512, f)) {
            int y, m, d;
            if (swscanf_s(line, L"[%04d-%02d-%02d", &y, &m, &d) == 3) {
                int entryVal = y * 10000 + m * 100 + d;
                if (entryVal >= cutoffVal) lines.push_back(line);
            } else {
                lines.push_back(line);
            }
        }
        fclose(f);
        _wfopen_s(&f, g_logPath, L"w");
        if (f) {
            for (const auto& l : lines) fwprintf_s(f, L"%s", l.c_str());
            fclose(f);
        }
    }
}

// ---------------------------------------------------------------------------
//  托盘
// ---------------------------------------------------------------------------
void InitTrayIcon() {
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd   = g_hWndMain;
    g_nid.uID    = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_hIconApp = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP));
    if (!g_hIconApp) g_hIconApp = (HICON)LoadImageW(NULL, MAKEINTRESOURCEW(32512), IMAGE_ICON, 0, 0, LR_SHARED);
    g_nid.hIcon = g_hIconApp;
    wcscpy(g_nid.szTip, L"护眼助手");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void UpdateTrayTooltip() {
    // v8.0：移除蓝光状态，显示下次休息倒计时
    WCHAR tip[128];
    int minLeft = g_nextBreakSec / 60;
    if (g_settings.enableBreak)
        StringCchPrintfW(tip, 128, L"护眼助手 | 距下次休息 %d 分钟", minLeft);
    else
        StringCchPrintfW(tip, 128, L"护眼助手 | 休息提醒已关闭");
    wcsncpy(g_nid.szTip, tip, 63); g_nid.szTip[63] = L'\0';
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void ShowTrayBalloon(const WCHAR* title, const WCHAR* msg) {
    g_nid.uFlags = NIF_INFO;
    wcsncpy(g_nid.szInfoTitle, title, 63); g_nid.szInfoTitle[63] = L'\0';
    wcsncpy(g_nid.szInfo, msg, 255); g_nid.szInfo[255] = L'\0';
    g_nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

void RemoveTrayIcon() { Shell_NotifyIconW(NIM_DELETE, &g_nid); }
