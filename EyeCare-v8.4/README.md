# EyeCare v8.4 Morning Mist

轻量级 Windows 护眼助手 —— 定时休息提醒 + 全屏休息遮罩 + 悬浮倒计时球 + 用眼统计。

纯 Win32 API + GDI+ 手绘，零第三方框架依赖，单文件 exe 双击即用。

![Platform](https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-0078D6)
![Version](https://img.shields.io/badge/version-8.4.0-2E7D5B)
[![License](https://img.shields.io/badge/license-MIT-2E7D5B)](LICENSE)

> **v8.x 已彻底移除蓝光过滤（Gamma Ramp）子系统**，只专注做好一件事：护眼提醒。

---

## 截图

| 晨雾绿主界面 | 自定义策略 |
|---|---|
| ![主界面](docs/screenshots/02-morning-mist.png) | ![自定义模式](docs/screenshots/04-custom-mode.png) |

> 更多对比图见 [`docs/screenshots/`](docs/screenshots/)：v8.3 改版前、改版后、v8.4 字号放大后。

---

## 功能

### 定时休息提醒
- **自定义策略**：自由设置工作时长（小时 + 分钟）与休息时长
- **20-20-20 预设**：每用眼 20 分钟，休息 20 秒，远眺 20 英尺
- **全屏休息遮罩**：翻页时钟倒计时 + 进度条 + 护眼动作指引，遮罩需满 5 秒方可跳过（ESC）
- 休息结束通知气泡

### 用眼统计
- 今日休息完成率（完成 / 跳过 / 总计）
- 近 7 天统计面板：用眼时长与完成率柱状图
- 数据存于 `%APPDATA%\EyeCare\stats.dat`，保留 365 天

### 空闲 / 锁屏检测
- 离开电脑超过 3 分钟自动暂停计时，回来后继续倒计时，不虚计用眼时间
- 主面板实时显示“空闲中”状态
- 锁屏期间不触发休息提醒

### 连续用眼警告
- 连续用眼超过 90 分钟：琥珀色警告 + 托盘气泡提醒
- 连续用眼超过 2 小时：红色警告，每 10 分钟重复提醒
- 完成一次休息后重置计数

### 开机自启 / 系统托盘
- 自启开关写入注册表，无需管理员权限
- 最小化到托盘，右键菜单操作，悬停显示当前状态
- 悬浮球贴边停靠，实时显示倒计时

---

## 界面

「晨雾绿」配色：浅雾绿背景、纯白卡片、极淡边框、单层柔和阴影，文字对比度充足。

- 主窗口：已用时间 / 距下次休息双栏卡片、进度条、今日完成统计、实心主按钮
- 休息遮罩：深墨绿点阵背景 + 翻页时钟
- 统计弹窗：7 日柱状图，今日高亮
- 悬浮球：贴边停靠的倒计时球

**DPI**：运行时声明 Per-Monitor V2 感知，窗口按真实 DPI 同步物理尺寸，125% / 150% 缩放下均无裁切。

---

## 下载

前往 [Releases](../../releases) 下载 `EyeCare.exe`，双击即用，无需安装、无需运行时。

- 仅支持 Windows 10 1803+ / Windows 11（x64）
- 程序只读写 `HKCU` 注册表与 `%APPDATA%\EyeCare`，不联网、不上传任何数据
- 未签名 exe 可能触发 SmartScreen 提示，选择“更多信息 → 仍要运行”即可

---

## 编译

### Windows（MSVC，推荐）

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

或在 “x64 Native Tools Command Prompt for VS 2022” 中运行 `build.bat`。

### Linux 交叉编译

```bash
sudo apt install mingw-w64 cmake
bash build.sh
# 或
cmake -S . -B build -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build build
```

产物为 `EyeCare.exe`（静态链接，无运行时依赖）。

> MinGW 编译的 exe 在部分杀毒软件上可能误报；对外分发建议用 MSVC 编译。

---

## 项目结构

```
EyeCare/
├── CMakeLists.txt              # 跨平台构建（MSVC / MinGW-w64）
├── build.bat                   # Windows 一键编译（自动定位 VS2022）
├── build.sh                    # Linux 交叉编译
├── publish.bat                 # 一键发布（提交 + 推送）
├── include/
│   ├── ec_config.h             # 颜色/排版/布局常量、全局状态声明、工具函数
│   ├── ec_core.h               # 设置/统计/计时 API
│   ├── ec_notify.h             # 通知去重/日志/托盘 API
│   ├── ec_render.h             # 渲染引擎 API
│   └── ec_ui.h                 # 各窗口过程与绘制入口
├── src/
│   ├── ec_config.cpp           # 全局状态单一所有权 + 布局引擎
│   ├── ec_core.cpp             # 注册表、统计、倒计时
│   ├── ec_notify.cpp           # NotifyManager、DebugLog、托盘
│   ├── ec_render.cpp           # 字体缓存、DPI、双缓冲、绘制原语、主题
│   ├── ec_ui_main.cpp          # 主窗口绘制/命中/消息过程
│   ├── ec_ui_break.cpp         # 全屏休息遮罩
│   ├── ec_ui_float.cpp         # 悬浮倒计时球
│   ├── ec_ui_stats.cpp         # 7 日统计弹窗
│   └── ec_app.cpp              # 入口、单实例、消息循环
├── tests/
│   └── eyecare_regression_test.py   # 10 场景回归测试
├── docs/
│   ├── DEVELOPMENT.md          # 架构与开发说明
│   ├── GRAYBOX_TEST_CHECKLIST.md
│   └── screenshots/            # 界面截图
├── .github/workflows/build.yml # CI：编译 + 回归测试
├── EyeCare.rc / resource.h / EyeCare.manifest / EyeCare.ico
├── LICENSE / README.md / CHANGELOG.md
```

**关键设计**

- **全局状态单一所有权**：所有 `g_*` 变量在 `ec_config.cpp` 定义一次，其余模块通过 `extern` 引用。
- **集中式布局**：主窗口的绘制与命中测试共用 `LayoutRects` / `ComputeLayout()` 计算出的同一套矩形，从根上杜绝坐标漂移。
- **防回归机制**：通知去重（3 种模式）、7 天轮转调试日志、状态生命周期管理完整保留。

---

## 使用

| 操作 | 方式 |
|---|---|
| 显示主窗口 | 双击托盘图标 / 右键菜单“显示主窗口” / 双击悬浮球 |
| 立即休息 | 主窗口“立即休息”按钮 / 右键菜单“立即休息” |
| 跳过休息 | 休息遮罩上点击按钮 / 按 ESC（需休息满 5 秒） |
| 打开调试日志 | 主窗口日志图标 / 快捷键 `Ctrl+Shift+Alt+D` |
| 7 日统计 | 主窗口统计图标 |
| 退出 | 右键菜单“退出” |

---

## 设置存储

| 数据 | 位置 |
|---|---|
| 用户设置 | 注册表 `HKCU\Software\EyeCare` |
| 开机自启 | 注册表 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| 统计数据 | `%APPDATA%\EyeCare\stats.dat` |
| 调试日志 | `%APPDATA%\EyeCare\debug.log` |

设置键：`BreakHours` / `BreakMinutes` / `BreakRestSec` / `BreakPreset` / `EnableBreak` / `ShowFloatBall` / `AutoStart`。

v7.x 遗留的 `Brightness` / `FilterMode` / `EnableFilter` 键读取时忽略、自然废弃（不主动删除，避免影响回滚）。

---

## 测试

```bash
python3 tests/eyecare_regression_test.py
# 退出码 0 = 全部通过
```

回归测试是针对提醒逻辑的 Python 状态机仿真（与 C++ 逻辑严格对应），覆盖计时、警告、去重、空闲补偿、锁屏解锁等 10 个场景。CI 会在每次 push 时自动执行编译与回归测试。

实机验收请参考 [灰度测试清单](docs/GRAYBOX_TEST_CHECKLIST.md)。

---

## 已知限制

- 125% 等非整数缩放比下，GDI+ 文字会落在半像素上，边缘略有抗锯齿模糊（放大字号可缓解，根治需更换渲染引擎）。
- `SetDeviceGammaRamp` 相关能力已随蓝光过滤一并移除。

---

## 文档

- [CHANGELOG.md](CHANGELOG.md) —— 逐版本变更记录
- [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) —— 架构、布局系统、状态生命周期表
- [docs/GRAYBOX_TEST_CHECKLIST.md](docs/GRAYBOX_TEST_CHECKLIST.md) —— 发布前实机灰度清单

---

## 许可证

[MIT License](LICENSE) © EyeCare Contributors
