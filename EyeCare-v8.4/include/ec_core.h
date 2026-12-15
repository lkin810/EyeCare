// ============================================================================
//  ec_core.h - 核心逻辑：设置持久化 / 统计 / 计时
// ============================================================================
#pragma once
#include "ec_config.h"

// 设置（注册表 HKCU\Software\EyeCare）—— v8.0 仅保留提醒相关键
void LoadSettings();
void SaveSettings();
BOOL SetAutoStart(BOOL enable);
BOOL CheckAutoStart();

// 统计
void GetStatsPath();
void LoadTodayStats();
void SaveStats();
void PruneOldStats();

// 计时
int  GetBreakIntervalSec();
int  GetBreakRestSec();
void UpdateCountdown();
