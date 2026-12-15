// ============================================================================
//  ec_core.cpp - 核心逻辑：设置持久化 / 统计 / 计时
//  v8.0：已彻底移除蓝光过滤（Gamma Ramp）子系统
// ============================================================================
#include "ec_core.h"
#include "ec_notify.h"

static const WCHAR* REG_PATH     = L"Software\\EyeCare";
static const WCHAR* AUTORUN_KEY  = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR* AUTORUN_NAME = L"EyeCare";

// ---------------------------------------------------------------------------
//  设置 — 注册表
//  说明：v8.0 忽略旧的 Brightness / FilterMode / EnableFilter 键（向后兼容，
//  老用户升级后不会报错，这些键被自然废弃，不再读写）
// ---------------------------------------------------------------------------
void LoadSettings() {
    g_settings.breakHours    = 1;
    g_settings.breakMinutes  = 0;
    g_settings.breakRestSec  = 30;
    g_settings.breakPreset   = 0;
    g_settings.enableBreak   = TRUE;
    g_settings.autoStart     = FALSE;
    g_settings.showFloatBall = TRUE;

    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return;
    DWORD size = sizeof(DWORD), val;
    if (RegQueryValueExW(hKey, L"BreakHours", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.breakHours = (int)val;
    size = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"BreakMinutes", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.breakMinutes = (int)val;
    size = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"BreakRestSec", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.breakRestSec = (int)val;
    size = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"BreakPreset", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.breakPreset = (int)val;
    size = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"EnableBreak", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.enableBreak = val ? TRUE : FALSE;
    size = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"ShowFloatBall", NULL, NULL, (LPBYTE)&val, &size) == ERROR_SUCCESS)
        g_settings.showFloatBall = val ? TRUE : FALSE;
    RegCloseKey(hKey);

    g_settings.autoStart = CheckAutoStart();

    // 范围校验
    if (g_settings.breakHours < 0 || g_settings.breakHours > 6) g_settings.breakHours = 1;
    if (g_settings.breakMinutes < 0 || g_settings.breakMinutes > 55) g_settings.breakMinutes = 0;
    if (g_settings.breakHours == 0 && g_settings.breakMinutes < 5) g_settings.breakMinutes = 5;
    if (g_settings.breakRestSec < 5 || g_settings.breakRestSec > 300) g_settings.breakRestSec = 30;
    if (g_settings.breakPreset < 0 || g_settings.breakPreset > 1) g_settings.breakPreset = 0;
}

void SaveSettings() {
    HKEY hKey; DWORD disp;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &hKey, &disp) != ERROR_SUCCESS)
        return;
    DWORD val;
    val = (DWORD)g_settings.breakHours;   RegSetValueExW(hKey, L"BreakHours", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    val = (DWORD)g_settings.breakMinutes; RegSetValueExW(hKey, L"BreakMinutes", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    val = (DWORD)g_settings.breakRestSec; RegSetValueExW(hKey, L"BreakRestSec", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    val = (DWORD)g_settings.breakPreset;  RegSetValueExW(hKey, L"BreakPreset", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    val = g_settings.enableBreak ? 1 : 0; RegSetValueExW(hKey, L"EnableBreak", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    val = g_settings.showFloatBall ? 1 : 0; RegSetValueExW(hKey, L"ShowFloatBall", 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
    RegCloseKey(hKey);
    SetAutoStart(g_settings.autoStart);
}

BOOL SetAutoStart(BOOL enable) {
    HKEY hKey;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, AUTORUN_KEY, 0, KEY_SET_VALUE, &hKey);
    if (result != ERROR_SUCCESS) return FALSE;
    if (enable) {
        WCHAR quoted[MAX_PATH + 4] = {};
        StringCchPrintfW(quoted, MAX_PATH + 4, L"\"%s\"", g_exePath);
        result = RegSetValueExW(hKey, AUTORUN_NAME, 0, REG_SZ, (const BYTE*)quoted, (DWORD)((wcslen(quoted) + 1) * sizeof(WCHAR)));
        RegCloseKey(hKey); return (result == ERROR_SUCCESS);
    } else {
        result = RegDeleteValueW(hKey, AUTORUN_NAME);
        RegCloseKey(hKey); return (result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND);
    }
}

BOOL CheckAutoStart() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, AUTORUN_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return FALSE;
    WCHAR val[MAX_PATH + 4] = {};
    DWORD size = sizeof(val);
    LONG result = RegQueryValueExW(hKey, AUTORUN_NAME, NULL, NULL, (LPBYTE)val, &size);
    RegCloseKey(hKey);
    if (result != ERROR_SUCCESS) return FALSE;
    WCHAR expected[MAX_PATH + 4] = {};
    StringCchPrintfW(expected, MAX_PATH + 4, L"\"%s\"", g_exePath);
    return (wcscmp(val, expected) == 0);
}

// ---------------------------------------------------------------------------
//  统计 — 使用 std::vector，永不越界
// ---------------------------------------------------------------------------
void GetStatsPath() {
    WCHAR appData[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        StringCchPrintfW(g_statsPath, MAX_PATH, L"%s\\EyeCare", appData);
        CreateDirectoryW(g_statsPath, NULL);
        StringCchCatW(g_statsPath, MAX_PATH, L"\\stats.dat");
    } else {
        StringCchCopyW(g_statsPath, MAX_PATH, L"stats.dat");
    }
}

void LoadTodayStats() {
    time_t now = time(NULL);
    struct tm tmNow;
    SafeLocalTime(now, &tmNow);
    g_todayStats.year  = tmNow.tm_year + 1900;
    g_todayStats.month = tmNow.tm_mon + 1;
    g_todayStats.day   = tmNow.tm_mday;
    g_todayStats.screenMinutes  = 0;
    g_todayStats.breakTotal     = 0;
    g_todayStats.breakComplete  = 0;
    g_todayStats.breakSkip      = 0;

    GetStatsPath();
    FILE* f = NULL; _wfopen_s(&f, g_statsPath, L"r");
    if (!f) return;

    WCHAR line[128];
    while (fgetws(line, 128, f)) {
        int y, m, d, sm, bt, bc, bs;
        if (swscanf_s(line, L"%d-%d-%d %d %d %d %d", &y, &m, &d, &sm, &bt, &bc, &bs) == 7) {
            if (y == g_todayStats.year && m == g_todayStats.month && d == g_todayStats.day) {
                g_todayStats.screenMinutes  = sm;
                g_todayStats.breakTotal     = bt;
                g_todayStats.breakComplete  = bc;
                g_todayStats.breakSkip      = bs;
                break;
            }
        }
    }
    fclose(f);
}

void SaveStats() {
    if (g_statsPath[0] == L'\0') return;
    std::vector<StatEntry> entries;
    FILE* f = NULL; _wfopen_s(&f, g_statsPath, L"r");
    if (f) {
        WCHAR line[128];
        while (fgetws(line, 128, f)) {
            StatEntry e;
            if (swscanf_s(line, L"%d-%d-%d %d %d %d %d", &e.y, &e.m, &e.d, &e.sm, &e.bt, &e.bc, &e.bs) == 7)
                entries.push_back(e);
        }
        fclose(f);
    }
    BOOL found = FALSE;
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].y == g_todayStats.year && entries[i].m == g_todayStats.month && entries[i].d == g_todayStats.day) {
            entries[i].sm = g_todayStats.screenMinutes;
            entries[i].bt = g_todayStats.breakTotal;
            entries[i].bc = g_todayStats.breakComplete;
            entries[i].bs = g_todayStats.breakSkip;
            found = TRUE; break;
        }
    }
    if (!found) {
        entries.push_back({ g_todayStats.year, g_todayStats.month, g_todayStats.day,
                            g_todayStats.screenMinutes, g_todayStats.breakTotal,
                            g_todayStats.breakComplete, g_todayStats.breakSkip });
    }
    _wfopen_s(&f, g_statsPath, L"w");
    if (f) {
        for (const auto& e : entries)
            fwprintf_s(f, L"%04d-%02d-%02d %d %d %d %d\n", e.y, e.m, e.d, e.sm, e.bt, e.bc, e.bs);
        fclose(f);
    }
}

void PruneOldStats() {
    if (g_statsPath[0] == L'\0') return;
    std::vector<StatEntry> entries;
    FILE* f = NULL; _wfopen_s(&f, g_statsPath, L"r");
    if (!f) return;
    WCHAR line[128];
    while (fgetws(line, 128, f)) {
        StatEntry e;
        if (swscanf_s(line, L"%d-%d-%d %d %d %d %d", &e.y, &e.m, &e.d, &e.sm, &e.bt, &e.bc, &e.bs) == 7)
            entries.push_back(e);
    }
    fclose(f);

    time_t cutoff = time(NULL) - 365 * 24 * 3600; // 保留 365 天
    struct tm tmCutoff; SafeLocalTime(cutoff, &tmCutoff);
    int cutoffVal = (tmCutoff.tm_year + 1900) * 10000 + (tmCutoff.tm_mon + 1) * 100 + tmCutoff.tm_mday;

    _wfopen_s(&f, g_statsPath, L"w");
    if (f) {
        for (const auto& e : entries) {
            int entryVal = e.y * 10000 + e.m * 100 + e.d;
            if (entryVal >= cutoffVal)
                fwprintf_s(f, L"%04d-%02d-%02d %d %d %d %d\n", e.y, e.m, e.d, e.sm, e.bt, e.bc, e.bs);
        }
        fclose(f);
    }
}

// ---------------------------------------------------------------------------
//  计时
// ---------------------------------------------------------------------------
int GetBreakIntervalSec() {
    if (g_settings.breakPreset == 1) return 20 * 60;
    int sec = (g_settings.breakHours * 60 + g_settings.breakMinutes) * 60;
    if (sec < 300) sec = 300;
    return sec;
}

int GetBreakRestSec() {
    if (g_settings.breakPreset == 1) return REST_DURATION_202020;
    return g_settings.breakRestSec;
}

void UpdateCountdown() {
    if (!g_settings.enableBreak) { g_nextBreakSec = 0; return; }
    int intervalSec = GetBreakIntervalSec();
    if (intervalSec <= 0) { g_nextBreakSec = 0; return; }
    time_t now = time(NULL);
    double elapsed = difftime(now, g_lastBreakEnd);
    g_nextBreakSec = intervalSec - (int)elapsed;
    if (g_nextBreakSec < 0) g_nextBreakSec = 0;
}
