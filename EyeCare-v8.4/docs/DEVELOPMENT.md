# EyeCare v7.6 开发文档

> 本文档面向接手开发的 AI 或人类开发者，详细记录架构设计、当前技术决策、已知限制和改进路线图。

---

## 一、架构总览

### 单文件架构

EyeCare 采用 **单 .cpp 文件** 架构（`EyeCare.cpp`，约 3600 行），所有逻辑、绘制、窗口过程都在这一个文件中。这是有意为之的设计——工具类应用优先保证编译简单、无构建配置歧义。

### 代码分区（自上而下）

| 行号范围 | 模块 | 说明 |
|----------|------|------|
| 1-38 | 头文件 & 版本注释 | 包含 `<gdiplus.h>`, `<wtsapi32.h>` 等 |
| 43-123 | `namespace C` | 全部颜色常量 + 语义别名（TEXT_PRIMARY 等） |
| 134-200 | `struct Theme` | 主题策略模式，支持换肤 |
| 200-260 | 全局状态 | g_dpiScale, g_useDwmAcrylic, g_breakCountdown 等 |
| 258-275 | `UpdateDpiScale()` | Per-Monitor V2 DPI 动态加载 |
| 500-900 | 配置/注册表读写 | SaveSettings / LoadSettings / SaveStats / LoadTodayStats |
| 900-1200 | 浮动球 | 悬浮球窗口过程、拖拽、液位动画 |
| 1200-1600 | 休息遮罩 | 全屏 overlay、像素时钟、进度条、护眼提示 |
| 1600-1930 | 绘制原语 | DrawRoundCard / DrawPixelSwitch / DrawGlassBgImpl 等 |
| 1934-1960 | `BakeLayout()` | 弹性间隙布局引擎 |
| 1960-2160 | 像素绘制原语 | DrawPixelCard / DrawPixelBorder / DrawPixelSwitch（legacy） |
| 2129-2160 | `namespace Typo` | 13 个排版角色 + Config 表 |
| 2166-2193 | `DrawStyledText()` | 统一文本渲染引擎 |
| 2195-2240 | `DrawPxText / DrawPxTextCenter` | 旧文本辅助函数（仍用于 overlay/stats） |
| 2800-3300 | `PaintContent()` | 主窗口绘制入口（Header/Time/Filter/Break/Settings） |
| 3100-3450 | `WndProc()` | 窗口过程 + WM_CREATE(WM_DPICHANGED 等) |

---

## 二、核心设计系统

### 2.1 颜色系统 — `namespace C`

两层结构：**底层物理色** + **上层语义别名**。

```
底层物理色（直接用 ARGB 值）：
  O / O2 / O3 / O4 / O5 / O_LT / O_BG    — 暖橙系列
  SAGE / SAGE_DARK / SAGE_LT / SAGE_BG     — 鼠尾草绿系列
  INK / I2 / I3                             — 墨色文字系列
  BG / BG2 / SURFACE / SURF2 / SURF3       — 背景层级
  BORDER / BORDER2 / GRID                   — 边框/分隔

语义别名（v7.6 新增，正在迁移）：
  TEXT_PRIMARY   = INK       — 核心标题/重要信息
  TEXT_SECONDARY = I2        — 副标题/模块说明
  TEXT_MUTED     = TEXT_DIM  — 标签/辅助提示/单位
  TEXT_FAINT     = TEXT_DARK — 占位符/禁用状态/极淡提示
```

**迁移状态**：主窗口绘制代码中约 30% 已用语义别名，其余仍直接引用 `C::INK` 等。目标全部迁移到语义名，方便换主题。

### 2.2 排版系统 — `namespace Typo`

13 个语义化排版角色，覆盖所有 UI 字号：

| Role | 基础字号 | 粗细 | 用途 |
|------|---------|------|------|
| HERO_TIME | 30px | Regular | 左侧英雄时间数字 |
| COUNTDOWN | 26px | Regular | 右侧倒计时数字 |
| BIG_NUM | 20px | Bold | 百分比/大倒计时 |
| APP_TITLE | 17px | Bold | "护眼助手" 标题 |
| SECTION_HEAD | 15px | Bold | Section 标题 |
| VALUE_NUM | 16px | Bold | 核心数据/按钮数字 |
| SUBTITLE | 16px | Regular | 模块副标/冒号 |
| BUTTON_TEXT | 14px | Bold | 按钮文字 |
| BODY | 12px | Regular | 正文/说明/标签 |
| LABEL | 13px | Bold | 警告/强调标签 |
| CAPTION | 11px | Regular | 次要信息/版本号 |
| TINY | 10px | Regular | 单位/注释 |
| MINI | 9px | Regular | 图表微标签 |

所有字号通过 `S()` 宏（`= g_dpiScale * baseValue`）缩放，然后 `DrawStyledText` 内 `int px = S(cfg.baseSize)` 强制整数像素。

### 2.3 布局引擎 — `BakeLayout()`

弹性间隙布局：每个 section 有 `baseHeight`（固定内容高度）和 `gapWeight`（弹性权重）。BakeLayout 计算出每个 section 的绝对 Y 坐标，存储在 `g_sections[i].computedY`。窗口高度变化（DPI 变化、用户拖拽边框等）后只需一行 `BakeLayout(newH)` 即可重排。

### 2.4 DWM 亚克力 — `g_useDwmAcrylic`

双路径自动适配：
- **Win11 22H2+**：`DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE, 3)` — 官方 API
- **Win10 1803+**：`DwmExtendFrameIntoClientArea` + `SetWindowCompositionAttribute` — 未公开 API

`DrawGlassBgImpl()` 根据 `g_useDwmAcrylic` 自动切换：
- `TRUE`：半透明背景（`0xDDF6F2ED`，~87% 不透明度）+ 降低光圈透明度 → DWM 模糊穿透
- `FALSE`：不透明背景（`0xFFF6F2ED`）+ 全透明度光圈 → 优雅降级

---

## 三、已知技术限制（GDI+ 三大缺陷）

### 3.1 文字渲染质量差

**现状**：GDI+ 的 `DrawString()` 使用灰度抗锯齿（AntiAliasGridFit），中文小字号（< 14px）发虚、发灰，边缘不锐利。

**根因**：GDI+ 不支持子像素渲染（Subpixel Rendering）。ClearType 虽然锐利，但在半透明玻璃上有彩色毛边（RGB 子像素偏移在 alpha 合成时暴露），所以当前选用 `AntiAliasGridFit` 作为折中。

**改进方案 → DirectWrite**（详见第四节）

### 3.2 阴影是假偏移矩形

**现状**：`DrawPixelCard` 的阴影是硬偏移 3px 的半透明矩形（`FillRectangle`），不是真实的高斯模糊投影。

**根因**：GDI+ 没有原生高斯模糊 API。可以用 `PathGradientBrush` 模拟软阴影，但每帧计算开销大。

**改进方案 → Direct2D**：`ID2D1Effect::GaussianBlur` 做真实模糊投影，一行代码搞定。

### 3.3 无 GPU 加速

**现状**：全部 GDI+ 绘制走 CPU 软件渲染，窗口内容复杂时（弥散光圈 + 多卡片 + 渐变）帧率可能不足。

**改进方案 → Direct2D**：硬件加速渲染，同时保持和 GDI+ 的互操作（`ID2D1GdiInteropRenderTarget`）。

---

## 四、改进路线图

按优先级排列，每项独立可交付。

### 4.1 ★★★ DirectWrite 文字渲染升级

**目标**：用 DirectWrite 替换 GDI+ 文字渲染，实现子像素级锐利中文显示。

**改动范围**：中等（新增 ~200 行，修改 ~50 行）

#### 技术方案

```cpp
// 1. 初始化（WM_CREATE 中，一次性）
IDWriteFactory* g_dwriteFactory = nullptr;
IDWriteTextFormat* g_textFormats[Typo::ROLE_COUNT] = {};

DWriteCreateFactory(
    DWRITE_FACTORY_TYPE_SHARED,
    __uuidof(IDWriteFactory),
    reinterpret_cast<IUnknown**>(&g_dwriteFactory));

for (int i = 0; i < Typo::ROLE_COUNT; i++) {
    const auto& cfg = Typo::CFG[i];
    int px = S(cfg.baseSize);
    g_dwriteFactory->CreateTextFormat(
        L"Microsoft YaHei", nullptr,
        cfg.bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        (float)px, L"zh-CN",
        &g_textFormats[i]);
}

// 2. 渲染函数 — 替换 DrawStyledText 内部实现
// 方案 A（推荐）：Direct2D 渲染（最佳质量 + GPU 加速）
//   需要先创建 ID2D1HwndRenderTarget，在 RenderTarget 上调用 DrawTextLayout
// 方案 B（最小改动）：GDI 互操作
//   ID2D1GdiInteropRenderTarget::GetDC() 获取 HDC，用 GDI DrawTextExW 绘制
//   优点：不改绘制管线，只改文字路径
//   缺点：不享受 GPU 加速

// 3. 方案 A 详细步骤（推荐）

// 3a. 在全局初始化时创建 D2D RenderTarget
ID2D1HwndRenderTarget* g_d2dRenderTarget = nullptr;
D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
    D2D1_RENDER_TARGET_TYPE_DEFAULT,
    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
    hWnd, D2D1::SizeU(width, height));
D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREAD, &g_d2dFactory);
g_d2dFactory->CreateHwndRenderTarget(&rtProps, &hwndProps, &g_d2dRenderTarget);

// 3b. 在 PaintDoubleBuffer 中使用 D2D 而非 GDI+ Graphics
//   g_d2dRenderTarget->BeginDraw();
//   ... 所有绘制改用 D2D API（DrawRoundedRectangle, FillRectangle 等）...
//   g_d2dRenderTarget->EndDraw();

// 3c. 文字渲染改用 D2D DrawText
//   g_d2dRenderTarget->DrawText(text, len, g_textFormats[role],
//       D2D1::RectF(x, y, x+maxW, y+maxH), g_brush[colorIdx]);
```

#### 迁移策略（渐进式，可和 GDI+ 共存）

1. **Phase 1 — 仅文字走 DirectWrite**：
   - 保留 GDI+ 做 `FillRectangle`/`DrawLine` 等非文字绘制
   - 新增 `DrawStyledTextDW()` 函数，用 `ID2D1GdiInteropRenderTarget` 把 D2D 文字混入 GDI+ 的 HDC
   - 好处：改动最小，文字质量立竿见影

2. **Phase 2 — 全部切 Direct2D**：
   - 所有绘制从 `Gdiplus::Graphics` 迁移到 `ID2D1HwndRenderTarget`
   - 享受 GPU 加速 + 高斯模糊阴影 + 子像素文字
   - 弥散光圈可用 `ID2D1RadialGradientBrush` 更优雅地实现

3. **Phase 3 — 独立渲染线程**（可选）：
   - D2D 本身支持多线程渲染
   - 可以在 `WM_PAINT` 中直接 `BeginDraw/EndDraw`，无需双缓冲

#### 注意事项

- `#include <d2d1.h>`, `#include <dwrite.h>` → 链接 `d2d1.lib`, `dwrite.lib`
- DPI 变化时需要 `g_d2dRenderTarget->Resize()` + 重建 TextFormat
- Win7 需要平台更新(KB2670838)才支持 D2D，可 fallback 到 GDI+
- `DrawStyledText` 中 `center=TRUE` 的居中逻辑，DirectWrite 用 `SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER)` 替代 `MeasureString` 手算

---

### 4.2 ★★★ 高斯模糊投影（配合 D2D）

**目标**：卡片阴影从硬偏移矩形改为真实高斯模糊。

**前提**：需要先完成 4.1 Phase 2（D2D 渲染管线）

```cpp
// Direct2D 高斯模糊投影 — 一行代码
ID2D1Effect* shadowEffect = nullptr;
g_d2dRenderTarget->CreateEffect(CLSID_D2D1Shadow, &shadowEffect);
shadowEffect->SetInput(0, cardBitmap);  // 卡片内容作为输入
shadowEffect->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, 8.0f);  // 模糊半径
// 用 DrawImage 把阴影绘制到目标位置（偏移 4px, 4px）
g_d2dRenderTarget->DrawImage(shadowEffect, D2D1::Point2F(x+4, y+4));
```

---

### 4.3 ★★ 设置区块 Radio Card 重设计

**目标**：将"自定义策略/20-20-20"的 segmented tab 改为独立圆角矩形选择卡片，描述文字归属到卡片内部。

**当前问题**：
- 两个选项挤在一行 segmented tab 里，没有空间放描述文字
- 用户反馈"选项布局的 UI 总感觉不够现代"

**设计方案**：

```
┌─────────────────────────┐  ┌─────────────────────────┐
│ ◉ 自定义策略              │  │ ○ 20-20-20 法则          │
│   自由设置工作和休息时长     │  │   每20分钟休息20秒        │
└─────────────────────────┘  └─────────────────────────┘
```

**改动要点**：
1. 每个选项是独立的圆角矩形卡片（`DrawRoundCard`），而非一个 tab 内的 segment
2. 选中态：`C::O` 描边 + 圆形 radio 指示器
3. 未选中态：`C::BORDER` 描边 + 空心圆
4. 描述文字用 `Typo::BODY` + `C::TEXT_MUTED`，放在标题下方
5. 点击区域：整张卡片可点（`HitTest` 改为检测卡片矩形而非按钮矩形）

**代码位置**：
- 绘制：`PaintContent()` 中搜索 `IDC_BTN_PRESET_CUSTOM` / `IDC_BTN_PRESET_202020`
- 布局：`BakeLayout()` 中 break section 的 `baseHeight` 需增加（从当前值 +30px 给描述行留空间）
- 点击检测：`WM_LBUTTONUP` 中对应的 `HitTest` 逻辑

---

### 4.4 ★ DWM 亚克力优化

**当前状态**：v7.6 已接入基本亚克力效果，自动适配 Win11/Win10。

**待优化**：
1. **GradientColor 色调调整**：当前 `0xDDF6F2ED`（暖奶油色），不同桌面壁纸下可能偏色。可考虑根据壁纸主色调动态调整（`Windows.UI.ViewManagement::UISettings::GetColorValue`）
2. **Acrylic 刷新闪烁**：Win10 未公开 API 在窗口移动/缩放时可能有短暂白闪。解决方案：用 `WM_NCPAINT` 双缓冲或在 `WM_ENTERSIZEMOVE` 时临时切回不透明模式
3. **亚克力 + 圆角**：当前 `SetWindowRgn` 裁剪圆角后，DWM 亚克力只在矩形区域内生效，圆角区域外是透明（不是亚克力）。解决方案：不用 `SetWindowRgn` 裁剪，改用 D2D 的 `PushAxisAlignedClip` + `FillRoundedRectangle` 实现圆角

---

### 4.5 ★ 浮动球升级

**当前**：独立顶层窗口 + `SetLayeredWindowAttributes` 透明 + GDI+ 绘制。

**改进方向**：
1. **D2D 渲染**：液位动画更流畅，可用 `ID2D1RadialGradientBrush` 做球体高光
2. **圆角裁剪**：`SetWindowRgn` 圆形裁剪改为 `DWMWA_WINDOW_CORNER_PREFERENCE` (Win11) 或 D2D 圆形 clip
3. **动画帧率**：当前 30fps 计时器，可改为 `requestAnimationFrame` 模式（VSync 同步）

---

### 4.6 长期方向：全 D2D 渲染管线

最终目标：将所有 GDI+ 绘制迁移到 Direct2D + DirectWrite。

**迁移清单**（按难度排序）：

| 步骤 | 内容 | 难度 | 依赖 |
|------|------|------|------|
| 1 | DirectWrite 文字渲染（Phase 1: GDI 互操作） | 低 | 无 |
| 2 | 卡片/圆角矩形改用 D2D `FillRoundedRectangle` | 中 | D2D RenderTarget |
| 3 | 弥散光圈改用 D2D `RadialGradientBrush` | 中 | 步骤 2 |
| 4 | 高斯模糊投影（`D2D1Shadow` effect） | 低 | 步骤 2 |
| 5 | 全部绘制走 D2D（删除 GDI+ 依赖） | 高 | 步骤 1-4 |
| 6 | 独立渲染线程 + VSync | 高 | 步骤 5 |

---

## 五、编译环境说明

### 依赖库

| 库 | 用途 | 链接方式 |
|----|------|----------|
| gdi32.lib | GDI 基础 | 系统 |
| gdiplus.lib | GDI+ 绘图 | 系统 |
| user32.lib | 窗口/消息 | 系统 |
| advapi32.lib | 注册表 | 系统 |
| shell32.lib | Shell API | 系统 |
| comctl32.lib | 通用控件 | 系统 |
| winmm.lib | 多媒体定时器 | 系统 |
| ole32.lib | COM 初始化 | 系统 |
| shfolder.lib | 特殊文件夹路径 | 系统 |
| wtsapi32.lib | 会话通知（锁屏检测） | 系统 |
| dwmapi.lib | DWM 亚克力 | 系统 |

### 未来新增依赖

| 库 | 用途 | 何时需要 |
|----|------|----------|
| d2d1.lib | Direct2D 渲染 | 4.1 Phase 2 |
| dwrite.lib | DirectWrite 文字 | 4.1 Phase 1 |

### build.bat 说明

双击即编译，自动查找 VS 2022：
1. 先检查 `cl` 是否已在 PATH（已在 VS Developer Command Prompt 中）
2. 用 `vswhere.exe` 定位 VS 安装路径（官方推荐方式）
3. Fallback 到硬编码路径（`C:\Program Files\Microsoft Visual Studio\2022\BuildTools` 等）
4. 调用 `vcvars64.bat` 初始化编译环境
5. `rc EyeCare.rc` → `cl /O2 /std:c++17 /utf-8 /EHsc /W4 /Iinclude src\*.cpp EyeCare.res /link ...`

---

## 六、重要代码陷阱

1. **`DrawText` 命名冲突**：Win32 API 有 `DrawText` 宏（→ `DrawTextW`），不可用作函数名。当前用 `DrawStyledText` 替代。
2. **BOM 字符**：源文件有 UTF-8 BOM（`\xEF\xBB\xBF`），字符串匹配编辑时需注意。
3. **ClearType 在玻璃上渗色**：`TextRenderingHintClearTypeGridFit` 在半透明背景上有 RGB 子像素毛边，必须用 `AntiAliasGridFit`。
4. **HasCJK dead code**：已清理。字体统一用 `Microsoft YaHei`，不做 CJK/拉丁分支。
5. **`S()` 宏**：所有像素值必须通过 `S(value)` 缩放（`= g_dpiScale * value`），硬编码像素值在 HiDPI 下会错位。
6. **`g_dpiScale < 1.0` 保护**：`UpdateDpiScale()` 末尾有 `if (g_dpiScale < 1.0f) g_dpiScale = 1.0f;`，防止 0 缩放崩溃。

---

## 七、版本历史速查

| 版本 | 关键改动 |
|------|---------|
| v6.1 | 用眼统计 + 空闲检测 + 连续用眼警告 |
| v6.2 | 像素深度 Bevel + 进度条紧迫色 + 柱状图 |
| v6.3 | 悬浮倒计时球 |
| v7.0 | 悬浮球开关设置 + 美化 |
| v7.1 | 自定义休息时长 + 9 项 bug 修复 |
| v7.2 | 明文中文替换 \xXXXX + BOM |
| v7.3 | 锁屏检测 + UI 重构（5 项） |
| v7.4 | Neo-Pixel Jelly 视觉升级 |
| v7.5 | 修复浮动球白色网格线 |
| **v7.6** | **Per-Monitor DPI V2 + Typo 排版系统 + DrawStyledText + DWM 亚克力 + 6 项视觉修复** |
| **v7.7** | **6 项运行时逻辑修复（通知风暴 / 时间统计 / 空闲锁屏 / 跨周期警告）** |
| **v7.8** | **5 项防回归机制（回归测试套件 / NotifyManager / 状态变量生命周期表 / 灰度测试清单 / DebugLog）** |
| **v8.0** | **移除蓝光过滤子系统；单文件 2343 行拆为 9 个 .cpp + 5 个 .h；引入 CMake** |
| **v8.2** | **多显示器 / 屏幕自适应加固（工作区钳制、显示器热插拔回收）** |
| **v8.3** | **Morning Mist 视觉重构：配色、字号、实心主按钮、集中式布局 LayoutRects** |
| **v8.4** | **全档字号再上调约 12%，窗口 720×556，修复标签与大数字重叠** |

---

## 八、★ v7.8 状态变量生命周期表（防回归机制 #3）

> 本节由 v7.8 防回归机制 #3 强制维护。每次修改全局状态变量时，**必须**同步更新此表。
> Bug #2、#4、#5 的根因都是"清除点遗漏"——文档化可有效防止此类问题。

### 8.1 核心计时状态

| 变量 | 类型 | 初始值 | 设置点（写入位置） | 清除点（重置位置） | 读取点 | 不变式 |
|------|------|--------|---------------------|---------------------|--------|--------|
| `g_lastBreakEnd` | `time_t` | `time(NULL)` (WinMain / WM_CREATE) | `CloseBreakOverlay()` (休息结束/跳过)<br>`WM_TIMER/COUNTDOWN` (空闲返回补偿)<br>`WM_WTSSESSION_CHANGE` (解锁补偿)<br>`IDM_TOGGLE_BREAK` (开启休息时重置) | 无（始终由 `time(NULL)` 或补偿更新） | `UpdateCountdown()`<br>`WM_TIMER/BREAK_CHECK` | `g_lastBreakEnd <= time(NULL)` |
| `g_nextBreakSec` | `int` | `0` | `UpdateCountdown()` (每秒) | `UpdateCountdown()` 中 `enable_break=FALSE` 时置 0 | `DrawToBuffer()` (UI 显示)<br>`WM_TIMER/COUNTDOWN` (触发判断) | `0 <= g_nextBreakSec <= GetBreakIntervalSec()` |
| `g_screenMinutes` | `int` | `0` | `WM_TIMER/SCREEN_TIME` (每分钟 +1) | 无（程序生命周期内单调递增） | `DrawToBuffer()` (UI 显示)<br>`SaveStats()` | `g_screenMinutes >= 0` |
| `g_continuousMinutes` | `int` | `0` | `WM_TIMER/SCREEN_TIME` (每分钟 +1) | `CloseBreakOverlay()` (休息完成时)<br>`WM_TIMER/COUNTDOWN` (空闲返回时)<br>`WM_WTSSESSION_CHANGE` (解锁时) | `DrawToBuffer()` (UI 显示 + 90/120 警告判断) | `g_continuousMinutes >= 0` |

### 8.2 警告去重状态

| 变量 | 类型 | 初始值 | 设置点 | 清除点 | 读取点 | 不变式 |
|------|------|--------|--------|--------|--------|--------|
| `g_warnedAt90Min` | `BOOL` | `FALSE` | `WM_TIMER/COUNTDOWN` (90min 警告触发后置 TRUE) | `CloseBreakOverlay()` (休息完成)<br>`WM_TIMER/COUNTDOWN` (空闲返回)<br>`WM_WTSSESSION_CHANGE` (解锁)<br>`NotifyManager::ResetCycle()` | `WM_TIMER/COUNTDOWN` (90min 警告去重判断) | 与 `g_continuousMinutes` 同周期内一致 |
| `g_lastWarnBalloonMin` | `int` | `0` | `WM_TIMER/COUNTDOWN` (120min+ 警告触发后记录当前分钟数) | 同 `g_warnedAt90Min` 的清除点 | `WM_TIMER/COUNTDOWN` (120min+ 警告去重判断) | `0 <= g_lastWarnBalloonMin <= g_continuousMinutes` |
| `NotifyManager::g_fired[]` | `BOOL[]` | `{}` (全 FALSE) | `NotifyManager::ShouldFire()` (触发后置 TRUE) | `NotifyManager::ResetCycle()` (休息完成/空闲返回/解锁时调用) | `NotifyManager::ShouldFire()` | ONCE_PER_CYCLE 模式的 key 周期内仅 TRUE 一次 |
| `NotifyManager::g_lastFiredTick[]` | `time_t[]` | `{}` (全 0) | `NotifyManager::ShouldFire()` (触发后记录 `time(NULL)`) | 无（程序生命周期内单调递增） | `NotifyManager::ShouldFire()` (THROTTLE 模式 cooldown 判断) | `g_lastFiredTick[key] <= time(NULL)` |

### 8.3 空闲与锁屏状态

| 变量 | 类型 | 初始值 | 设置点 | 清除点 | 读取点 | 不变式 |
|------|------|--------|--------|--------|--------|--------|
| `g_isIdle` | `BOOL` | `FALSE` | `WM_TIMER/COUNTDOWN` (idleMs > 180000 时置 TRUE)<br>`WM_WTSSESSION_CHANGE` (锁屏时置 TRUE) | `WM_TIMER/COUNTDOWN` (idleMs <= 180000 时置 FALSE)<br>`WM_WTSSESSION_CHANGE` (解锁时置 FALSE) | `WM_TIMER/SCREEN_TIME` (阻止 screenMinutes 累计)<br>`WM_TIMER/COUNTDOWN` (阻止休息触发与警告)<br>`DrawToBuffer()` (UI 显示"空闲中") | 锁屏时 `g_isIdle` 必为 TRUE |
| `g_isLocked` | `BOOL` | `FALSE` | `WM_WTSSESSION_CHANGE` (WTS_SESSION_LOCK) | `WM_WTSSESSION_CHANGE` (WTS_SESSION_UNLOCK) | 同 `g_isIdle` 的读取点 | `g_isLocked == TRUE` 时 `g_isIdle` 必为 TRUE |
| `g_idleStartTick` | `ULONGLONG` | `0` | `WM_TIMER/COUNTDOWN` (进入空闲时 `GetTickCount64()`)<br>`WM_WTSSESSION_CHANGE` (锁屏时，仅当 `!g_isIdle`) | 无（每次进入空闲/锁屏时覆写） | `WM_TIMER/COUNTDOWN` (空闲返回时计算补偿)<br>`WM_WTSSESSION_CHANGE` (解锁时计算补偿) | `g_isIdle == FALSE` 时此值无意义 |

### 8.4 休息遮罩状态

| 变量 | 类型 | 初始值 | 设置点 | 清除点 | 读取点 | 不变式 |
|------|------|--------|--------|--------|--------|--------|
| `g_hWndBreak` | `HWND` | `NULL` | `ShowBreakOverlay()` (CreateWindowExW 返回值) | `CloseBreakOverlay()` (DestroyWindow 后置 NULL) | `WM_TIMER/*` (所有定时器均检查 `!g_hWndBreak`)<br>`ShowBreakOverlay()` (避免重复创建) | `g_hWndBreak == NULL || IsWindow(g_hWndBreak)` |
| `g_breakCountdown` | `int` | `0` | `ShowBreakOverlay()` (初始化为 `g_breakTotalTime`)<br>`BreakOverlayProc/WM_TIMER` (每秒 -1) | `CloseBreakOverlay()` (实际不重置，依赖 `g_hWndBreak = NULL` 失效) | `DrawBreakToBuffer()` (UI 显示)<br>`CloseBreakOverlay()` (判断跳过 vs 完成) | `g_hWndBreak == NULL` 时此值无意义 |
| `g_breakTotalTime` | `int` | `0` | `ShowBreakOverlay()` (初始化为 `GetBreakRestSec()`) | 无（每次 ShowBreakOverlay 覆写） | `DrawBreakToBuffer()` (进度条计算) | `g_breakTotalTime == GetBreakRestSec()` (打开遮罩时) |

### 8.5 统计状态

| 变量 | 类型 | 初始值 | 设置点 | 清除点 | 读取点 | 不变式 |
|------|------|--------|--------|--------|--------|--------|
| `g_todayStats` | `DailyStats` | `{}` | `LoadTodayStats()` (启动时从文件读)<br>`WM_TIMER/SCREEN_TIME` (screenMinutes++)<br>`CloseBreakOverlay()` (breakTotal/Complete/Skip++) | `LoadTodayStats()` (跨天时重置) | `DrawToBuffer()` (UI 显示)<br>`DrawStatsToBuffer()` (统计图)<br>`SaveStats()` | `g_todayStats.year/month/day` 始终为今日 |
| `g_screenMinutes` | `int` | `0` | `WM_TIMER/SCREEN_TIME` | 无（保存到 `g_todayStats.screenMinutes` 后不重置） | UI 显示 | `g_screenMinutes >= g_todayStats.screenMinutes` (本进程内) |

### 8.6 修改全局状态的检查清单

**每次修改全局状态变量时，必须逐项确认：**

- [ ] 此变量的"设置点"是否需要新增？若新增，是否同时考虑了"清除点"？
- [ ] 此变量的"清除点"是否完整？特别是 `g_continuousMinutes` 重置时，必须同步重置 `g_warnedAt90Min`、`g_lastWarnBalloonMin`、`NotifyManager::ResetCycle()`。
- [ ] 此变量的"不变式"是否仍然成立？特别是 `g_isIdle` 与 `g_isLocked` 的耦合关系。
- [ ] 是否需要更新 `EC_LOG` 调用，记录此变量的关键变化？
- [ ] 是否需要更新 Python 仿真器 `eyecare_regression_test.py` 中对应的状态机？
- [ ] 是否需要新增回归测试用例，覆盖此变量的新逻辑？

---

## 九、给接手 AI 的快速上手指南

1. **读 `EyeCare.cpp` 一个文件就够了**，全部逻辑在里面
2. **颜色找 `namespace C`**，字号找 `namespace Typo`，布局找 `BakeLayout()`
3. **要改文字渲染 → 看第四节 4.1**，DirectWrite 方案已写好代码框架
4. **要改 UI 布局 → 改 `baseHeight` + `gapWeight`**，在 `g_sections[]` 初始化处
5. **要加新控件 → 三步**：① resource.h 加 ID ② PaintContent 画 ③ WndProc 处理点击
6. **DPI 安全**：所有像素值用 `S()` 宏，字号用 `DrawStyledText` 或 `SF()`
7. **build.bat 双击即编译**，VS 2022 Build Tools 自动检测
