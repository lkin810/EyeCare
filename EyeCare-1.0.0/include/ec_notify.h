// ============================================================================
//  ec_notify.h - 通知去重 / 调试日志 / 托盘图标
// ============================================================================
#pragma once
#include "ec_config.h"

// ---------------------------------------------------------------------------
//  NotifyManager：统一通知去重（防回归机制 #2）
// ---------------------------------------------------------------------------
namespace NotifyManager {
    enum NotifyKey {
        KEY_WARN_90MIN,
        KEY_WARN_120MIN_PLUS,
        KEY_BREAK_DONE,
        KEY_APP_START,
        KEY_COUNT
    };
    enum DedupMode { MODE_ONCE_PER_CYCLE, MODE_THROTTLE_N_MIN, MODE_ALWAYS };
    struct NotifyConfig { DedupMode mode; int throttleMinutes; };

    void ResetCycle();
    BOOL ShouldFire(NotifyKey key, time_t now);
    BOOL Fire(NotifyKey key, const WCHAR* title, const WCHAR* msg, time_t now);
}

// ---------------------------------------------------------------------------
//  DebugLog：用户感知层调试日志（防回归机制 #5）
// ---------------------------------------------------------------------------
namespace DebugLog {
    void Init();
    BOOL IsEnabled();
    const WCHAR* GetLogPath();
    void OpenLogFolder();
    void Write(const WCHAR* msg);
    void Toggle();
    void PruneOldLog();
}

// 调试日志宏
#define EC_LOG(msg) do { if (DebugLog::IsEnabled()) DebugLog::Write(msg); } while(0)
#define EC_LOGF(fmt, ...) do { \
    if (DebugLog::IsEnabled()) { \
        WCHAR _ecLogBuf[512]; \
        StringCchPrintfW(_ecLogBuf, 512, fmt, __VA_ARGS__); \
        DebugLog::Write(_ecLogBuf); \
    } \
} while(0)

// ---------------------------------------------------------------------------
//  托盘
// ---------------------------------------------------------------------------
void InitTrayIcon();
void RemoveTrayIcon();
void UpdateTrayTooltip();
void ShowTrayBalloon(const WCHAR* title, const WCHAR* msg);
