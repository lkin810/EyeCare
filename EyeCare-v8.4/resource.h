// resource.h - EyeCare Resource Definitions v8.4 Morning Mist
#pragma once

#ifndef IDC_STATIC
#define IDC_STATIC            -1
#endif

// Icon
#define IDI_APP               101

// Break reminder dialog (legacy, kept for compat)
#define IDD_BREAK             203

// Main window custom-drawn control IDs
// v8.0: 已移除 IDC_BTN_FILTER / IDC_BTN_FILTER_ALT / IDC_SLIDER_FILTER（蓝光过滤）
#define IDC_BTN_MINIMIZE      2009
#define IDC_BTN_CLOSE         2010
#define IDC_BTN_RESET         2011   // Break Now button

// Switch IDs
// v8.0: 已移除 IDC_BTN_FILTER_SWITCH（蓝光开关）
#define IDC_BTN_BREAK_SWITCH   2021   // Timed Break switch
#define IDC_BTN_AUTOSTART_SWITCH 2022 // Auto-start switch
#define IDC_BTN_FLOATBALL_SWITCH 2023 // Float ball toggle switch

// Break time adjuster buttons
#define IDC_BTN_HOUR_DEC      2030
#define IDC_BTN_HOUR_INC      2031
#define IDC_BTN_MIN_DEC       2032
#define IDC_BTN_MIN_INC       2033
#define IDC_BTN_REST_DEC      2034
#define IDC_BTN_REST_INC      2035

// Preset buttons
#define IDC_BTN_PRESET_CUSTOM  2040
#define IDC_BTN_PRESET_202020  2041

// Stats button
#define IDC_BTN_STATS          2050
#define IDC_BTN_LOG            2051

// Break dialog controls (legacy)
#define IDC_BREAK_TEXT        1101
#define IDC_BREAK_SKIP        1102
#define IDC_BREAK_PROGRESS    1103
#define IDC_BREAK_TIME        1104

// Tray menu commands
// v8.0: 已移除 IDM_TOGGLE_FILTER
#define IDM_TOGGLE_BREAK      4002
#define IDM_SHOW              4003
#define IDM_ABOUT             4004
#define IDM_EXIT              4005

// Float ball menu commands
#define IDM_FLOATBALL_TOGGLE  4010

// Custom message
#define WM_TRAYICON           (WM_USER + 100)
