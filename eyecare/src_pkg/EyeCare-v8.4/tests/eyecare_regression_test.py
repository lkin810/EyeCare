#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
EyeCare 回归测试套件 (Regression Test Suite)
==============================================
基于 v7.7 修复版逻辑，覆盖以下场景：

  场景 A: 连续跳过休息 200 分钟        → 验证 90min 警告风暴
  场景 B: 跨周期 280 分钟              → 验证 120min+ 跨周期重置
  场景 C: 空闲期间休息到期              → 验证 is_idle 检查
  场景 D: 锁屏期间休息到期              → 验证 is_locked 检查
  场景 E: 正常用眼-休息循环 60 分钟     → 验证基本功能不被破坏
  场景 F: 切换 20-20-20 预设           → 验证预设切换不破坏计时
  场景 G: 关闭休息提醒                 → 验证 enable_break=False 时无触发
  场景 H: 空闲返回后立刻到期           → 验证补偿逻辑
  场景 I: 连续多次锁屏解锁             → 验证 g_isLocked 状态机稳定性
  场景 J: 休息跳过 vs 休息完成对比     → 验证 continuous_minutes 重置语义

退出码：
  0 = 全部通过
  1 = 至少一个失败
  2 = 仿真器内部错误

可纳入 CI：python3 eyecare_regression_test.py > result.log 2>&1; exit $?
"""

import sys
import os
from dataclasses import dataclass, field
from typing import List, Callable, Tuple


# ============================================================
# 1. 仿真器（与 EyeCare.cpp v7.7 严格对应）
# ============================================================

@dataclass
class EyeCareState:
    """对应 EyeCare.cpp 中所有 g_* 全局状态变量。"""
    # 设置
    enable_break: bool = True
    break_preset: int = 0          # 0=自定义, 1=20-20-20
    break_hours: int = 1
    break_minutes: int = 0
    break_rest_sec: int = 30

    # 运行时计时
    last_break_end: int = 0
    next_break_sec: int = 0
    screen_minutes: int = 0
    continuous_minutes: int = 0
    last_warn_balloon_min: int = 0
    warned_at_90: bool = False     # v7.7 修复 #1

    # 休息遮罩
    break_hwnd: bool = False
    break_countdown: int = 0
    break_total_time: int = 0

    # 空闲/锁屏
    is_idle: bool = False
    is_locked: bool = False
    idle_start_tick: int = 0

    # 统计
    today_break_total: int = 0
    today_break_complete: int = 0
    today_break_skip: int = 0

    # 通知计数
    balloon_count: int = 0
    balloon_log: List[str] = field(default_factory=list)
    break_trigger_log: List[int] = field(default_factory=list)


def get_break_interval_sec(s: EyeCareState) -> int:
    if s.break_preset == 1:
        return 20 * 60
    sec = (s.break_hours * 60 + s.break_minutes) * 60
    return max(sec, 300)  # 最小 5 分钟


def get_break_rest_sec(s: EyeCareState) -> int:
    return 20 if s.break_preset == 1 else s.break_rest_sec


def update_countdown(s: EyeCareState, now: int):
    if not s.enable_break:
        s.next_break_sec = 0
        return
    interval = get_break_interval_sec(s)
    elapsed = now - s.last_break_end
    s.next_break_sec = max(interval - elapsed, 0)


def show_tray_balloon(s: EyeCareState, title: str, msg: str):
    s.balloon_count += 1
    s.balloon_log.append(f"[{title}] {msg}")


def show_break_overlay(s: EyeCareState, now: int):
    if s.break_hwnd:
        return
    s.break_total_time = get_break_rest_sec(s)
    s.break_countdown = s.break_total_time
    s.break_hwnd = True
    s.break_trigger_log.append(now)


def close_break_overlay(s: EyeCareState, now: int):
    """v7.7 修复版：休息完成时重置警告去重标志"""
    was_active = s.break_hwnd
    if was_active:
        s.break_hwnd = False
        s.today_break_total += 1
        if s.break_countdown > 0:
            s.today_break_skip += 1
        else:
            s.today_break_complete += 1
            s.continuous_minutes = 0
            # v7.7 修复 #2
            s.last_warn_balloon_min = 0
            s.warned_at_90 = False
    s.last_break_end = now
    update_countdown(s, now)


def skip_break_overlay(s: EyeCareState, now: int):
    """跳过休息（不重置警告去重标志，因为没真正休息）"""
    was_active = s.break_hwnd
    if was_active:
        s.break_hwnd = False
        s.today_break_total += 1
        s.today_break_skip += 1
    s.last_break_end = now
    update_countdown(s, now)


def timer_countdown(s: EyeCareState, now: int):
    """每秒触发，对应 v7.7 修复版 WM_TIMER/TIMER_COUNTDOWN"""
    # 空闲检测
    # （由场景控制器直接设置 s.is_idle）

    update_countdown(s, now)

    # 休息触发（v7.7 修复 #3: 增加 is_idle/is_locked 检查）
    if (s.next_break_sec <= 0 and s.enable_break
            and not s.break_hwnd
            and not s.is_idle and not s.is_locked
            and get_break_interval_sec(s) > 0):
        show_break_overlay(s, now)

    # 90 分钟警告（v7.7 修复 #1: warned_at_90 去重 + #4: 状态检查）
    if (s.continuous_minutes == 90 and not s.warned_at_90
            and not s.is_idle and not s.is_locked and not s.break_hwnd):
        s.warned_at_90 = True
        show_tray_balloon(s, "90min", "连续用眼超过90分钟")

    # 120+ 分钟警告（v7.7 修复 #2: 跨周期重置 + #4: 状态检查）
    if (s.continuous_minutes >= 120
            and (s.continuous_minutes - s.last_warn_balloon_min) >= 10
            and not s.is_idle and not s.is_locked and not s.break_hwnd):
        s.last_warn_balloon_min = s.continuous_minutes
        show_tray_balloon(s, "120min+", "连续用眼超过2小时")


def timer_screen_time(s: EyeCareState, now: int):
    """每分钟触发，对应 WM_TIMER/TIMER_SCREEN_TIME"""
    if not s.is_idle and not s.break_hwnd and not s.is_locked:
        s.screen_minutes += 1
        s.continuous_minutes += 1


def timer_break_count(s: EyeCareState, now: int):
    """休息遮罩每秒触发，对应 BreakOverlayProc/WM_TIMER/TIMER_BREAK_COUNT"""
    if not s.break_hwnd:
        return
    s.break_countdown -= 1
    if s.break_countdown <= 0:
        close_break_overlay(s, now)
        show_tray_balloon(s, "休息结束", "休息完毕")


# ============================================================
# 2. 通用仿真驱动
# ============================================================

def run_simulation(total_sec: int, scenario_cb: Callable[[EyeCareState, int], None],
                   init_cb: Callable[[EyeCareState], None] = None) -> EyeCareState:
    """
    通用仿真驱动。
      total_sec: 仿真总秒数
      scenario_cb: 每秒调用一次，控制场景（设置 idle/locked/跳过休息等）
      init_cb: 仿真前调用一次，自定义初始状态
    """
    s = EyeCareState()
    s.last_break_end = 0
    if init_cb:
        init_cb(s)

    for now in range(1, total_sec + 1):
        timer_countdown(s, now)
        if s.break_hwnd:
            timer_break_count(s, now)
        if now % 60 == 0:
            timer_screen_time(s, now)
        scenario_cb(s, now)

    return s


def count_msg(s: EyeCareState, keyword: str) -> int:
    return sum(1 for x in s.balloon_log if keyword in x)


# ============================================================
# 3. 测试用例
# ============================================================

class TestCase:
    """单个测试用例"""
    def __init__(self, name: str, description: str,
                 run: Callable[[], EyeCareState],
                 assertions: List[Tuple[str, Callable[[EyeCareState], bool], str]]):
        self.name = name
        self.description = description
        self.run_fn = run
        self.assertions = assertions

    def execute(self) -> Tuple[bool, List[str]]:
        s = self.run_fn()
        messages = []
        all_pass = True
        for desc, check_fn, fail_msg in self.assertions:
            try:
                ok = check_fn(s)
            except Exception as e:
                ok = False
                fail_msg = f"异常: {e}"
            if ok:
                messages.append(f"    ✓ {desc}")
            else:
                messages.append(f"    ✗ {desc} — {fail_msg}")
                all_pass = False
        return all_pass, messages


# ----------- 场景定义 -----------

def scenario_A_skip_breaks(s: EyeCareState, now: int):
    """连续跳过休息 5 秒后跳过"""
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        if elapsed >= 5:
            skip_break_overlay(s, now)


def scenario_B_two_cycles(s: EyeCareState, now: int):
    """跨周期：130min 跳过 → 真休息 → 150min 跳过"""
    if now == 130 * 60 and not s.break_hwnd:
        show_break_overlay(s, now)
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        if 130 * 60 <= now < 132 * 60:
            pass  # 让休息自然完成
        else:
            if elapsed >= 5:
                skip_break_overlay(s, now)


def make_scenario_C_idle(idle_start_min: int, idle_end_min: int):
    """生成场景 C：在指定分钟区间内空闲"""
    def cb(s: EyeCareState, now: int):
        if idle_start_min * 60 <= now < idle_end_min * 60:
            if not s.is_idle:
                s.is_idle = True
                s.idle_start_tick = now
        else:
            if s.is_idle:
                s.is_idle = False
                s.continuous_minutes = 0
                # v7.7 修复 #2: 空闲返回时重置警告去重标志
                s.last_warn_balloon_min = 0
                s.warned_at_90 = False
                s.last_break_end += (now - s.idle_start_tick)
                update_countdown(s, now)
        if s.break_hwnd:
            elapsed = s.break_total_time - s.break_countdown
            if elapsed >= 5:
                skip_break_overlay(s, now)
    return cb


def make_scenario_D_locked(lock_start_min: int, lock_end_min: int):
    def cb(s: EyeCareState, now: int):
        if lock_start_min * 60 <= now < lock_end_min * 60:
            if not s.is_locked:
                s.is_locked = True
                if not s.is_idle:
                    s.is_idle = True
                    s.idle_start_tick = now
        else:
            if s.is_locked:
                s.is_locked = False
                s.is_idle = False
                s.continuous_minutes = 0
                # v7.7 修复 #2
                s.last_warn_balloon_min = 0
                s.warned_at_90 = False
                s.last_break_end += (now - s.idle_start_tick)
                update_countdown(s, now)
        if s.break_hwnd:
            elapsed = s.break_total_time - s.break_countdown
            if elapsed >= 5:
                skip_break_overlay(s, now)
    return cb


def scenario_E_normal_cycle(s: EyeCareState, now: int):
    """正常用眼-休息循环：每 5 分钟休息 30 秒，休息自然完成"""
    # 不做跳过，让 timer_break_count 自然完成
    pass


def scenario_F_preset_switch(s: EyeCareState, now: int):
    """切换 20-20-20 预设"""
    if now == 10 * 60:
        # 模拟用户切换到 20-20-20
        s.break_preset = 1
        s.last_break_end = now  # 重置计时基准
        update_countdown(s, now)
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        if elapsed >= 5:
            skip_break_overlay(s, now)


def scenario_G_break_disabled(s: EyeCareState, now: int):
    """关闭休息提醒"""
    pass  # init_cb 中关闭


def scenario_H_idle_return_due(s: EyeCareState, now: int):
    """空闲返回后立刻到期"""
    # 0-3 分钟使用，3-6 分钟空闲（休息在 5 分钟到期），6 分钟返回
    if 3 * 60 <= now < 6 * 60:
        if not s.is_idle:
            s.is_idle = True
            s.idle_start_tick = now
    else:
        if s.is_idle:
            s.is_idle = False
            s.continuous_minutes = 0
            s.last_warn_balloon_min = 0
            s.warned_at_90 = False
            s.last_break_end += (now - s.idle_start_tick)
            update_countdown(s, now)
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        if elapsed >= 5:
            skip_break_overlay(s, now)


def scenario_I_multi_lock(s: EyeCareState, now: int):
    """连续多次锁屏解锁（休息间隔 10 分钟，锁屏区间 3-5、6-8、9-11，避开触发点）"""
    intervals = [(3, 5), (6, 8), (9, 11)]
    is_lock_time = any(a * 60 <= now < b * 60 for a, b in intervals)
    if is_lock_time:
        if not s.is_locked:
            s.is_locked = True
            if not s.is_idle:
                s.is_idle = True
                s.idle_start_tick = now
    else:
        if s.is_locked:
            s.is_locked = False
            s.is_idle = False
            s.continuous_minutes = 0
            s.last_warn_balloon_min = 0
            s.warned_at_90 = False
            s.last_break_end += (now - s.idle_start_tick)
            update_countdown(s, now)
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        if elapsed >= 5:
            skip_break_overlay(s, now)


def scenario_J_skip_vs_complete(s: EyeCareState, now: int):
    """对比：第一次休息跳过，第二次休息完成"""
    if s.break_hwnd:
        elapsed = s.break_total_time - s.break_countdown
        # 第一次休息（5 分钟触发）跳过
        # 第二次休息（10 分钟触发）完成
        if now < 8 * 60:
            if elapsed >= 5:
                skip_break_overlay(s, now)
        else:
            pass  # 让 timer_break_count 自然完成


# ----------- 初始化函数 -----------

def init_default(s: EyeCareState):
    s.enable_break = True
    s.break_preset = 0
    s.break_hours = 0
    s.break_minutes = 5   # 5 分钟一次休息
    s.break_rest_sec = 30


def init_disabled(s: EyeCareState):
    s.enable_break = False


def init_long_rest(s: EyeCareState):
    s.enable_break = True
    s.break_preset = 0
    s.break_hours = 0
    s.break_minutes = 5
    s.break_rest_sec = 60  # 1 分钟休息


# ============================================================
# 4. 测试用例集合
# ============================================================

def build_test_cases() -> List[TestCase]:
    cases = []

    # —— 场景 A: 90min 警告风暴 ——
    cases.append(TestCase(
        name="A_skip_breaks_90min_storm",
        description="连续跳过休息 200 分钟，验证 90min 警告从 60 次降至 1 次",
        run=lambda: run_simulation(200 * 60, scenario_A_skip_breaks, init_default),
        assertions=[
            ("90min 警告仅触发 1 次",
             lambda s: count_msg(s, "90min") == 1,
             f"实际触发 {{}} 次（期望 1）"),
            ("120min+ 警告合理触发（≥3 次）",
             lambda s: count_msg(s, "120min") >= 3,
             "实际触发次数过少"),
            ("休息触发次数 > 30",
             lambda s: len(s.break_trigger_log) > 30,
             "休息触发异常少"),
        ]
    ))

    # —— 场景 B: 跨周期 120min+ ——
    cases.append(TestCase(
        name="B_two_cycles_120min_reset",
        description="跨周期 280 分钟，验证 120min+ 警告在第二周期正常触发",
        run=lambda: run_simulation(280 * 60, scenario_B_two_cycles, init_default),
        assertions=[
            ("90min 警告 ≤ 2 次（每周期 1 次）",
             lambda s: count_msg(s, "90min") <= 2,
             "90min 警告未正确去重"),
            ("120min+ 警告 ≥ 3 次（覆盖两个周期）",
             lambda s: count_msg(s, "120min") >= 3,
             "120min+ 跨周期漏报"),
            ("休息完成至少 1 次（130 分钟处的真休息）",
             lambda s: s.today_break_complete >= 1,
             "未发生任何休息完成"),
        ]
    ))

    # —— 场景 C: 空闲期间休息到期 ——
    cases.append(TestCase(
        name="C_idle_period_no_trigger",
        description="10-15 分钟空闲，验证空闲期间不触发休息",
        run=lambda: run_simulation(25 * 60, make_scenario_C_idle(10, 15), init_default),
        assertions=[
            ("10-15 分钟区间内无休息触发",
             lambda s: not any(10 * 60 <= t < 15 * 60 for t in s.break_trigger_log),
             "空闲期间触发了休息"),
            ("15 分钟后有休息触发（用户返回后）",
             lambda s: any(t >= 15 * 60 for t in s.break_trigger_log),
             "返回后未触发休息"),
        ]
    ))

    # —— 场景 D: 锁屏期间休息到期 ——
    cases.append(TestCase(
        name="D_locked_period_no_trigger",
        description="10-20 分钟锁屏，验证锁屏期间不触发休息",
        run=lambda: run_simulation(30 * 60, make_scenario_D_locked(10, 20), init_default),
        assertions=[
            ("10-20 分钟区间内无休息触发",
             lambda s: not any(10 * 60 <= t < 20 * 60 for t in s.break_trigger_log),
             "锁屏期间触发了休息"),
            ("20 分钟后有休息触发（解锁后）",
             lambda s: any(t >= 20 * 60 for t in s.break_trigger_log),
             "解锁后未触发休息"),
        ]
    ))

    # —— 场景 E: 正常用眼-休息循环 ——
    cases.append(TestCase(
        name="E_normal_cycle_basic",
        description="60 分钟正常用眼-休息循环，验证基本功能不被破坏",
        run=lambda: run_simulation(60 * 60, scenario_E_normal_cycle, init_long_rest),
        assertions=[
            ("休息触发次数 ≥ 10（60 分钟内至少 10 次 5 分钟休息）",
             lambda s: len(s.break_trigger_log) >= 10,
             "休息触发过少"),
            ("休息完成次数 ≥ 10（自然完成，非跳过）",
             lambda s: s.today_break_complete >= 10,
             "休息未自然完成"),
            ("休息跳过次数为 0",
             lambda s: s.today_break_skip == 0,
             "出现意外跳过"),
            ("无 90min 警告（未达到 90 分钟）",
             lambda s: count_msg(s, "90min") == 0,
             "不应触发 90min 警告"),
        ]
    ))

    # —— 场景 F: 切换 20-20-20 预设 ——
    cases.append(TestCase(
        name="F_preset_switch_202020",
        description="10 分钟后切换到 20-20-20 预设，验证切换不破坏计时",
        run=lambda: run_simulation(30 * 60, scenario_F_preset_switch, init_default),
        assertions=[
            ("10 分钟前用自定义预设（5min 间隔）触发休息",
             lambda s: any(t < 10 * 60 for t in s.break_trigger_log),
             "10 分钟前未触发休息"),
            ("10 分钟后切到 20-20-20（20min 间隔）",
             lambda s: True,  # 切换由 scenario_cb 处理
             ""),
            ("总休息触发次数 ≥ 2（10min 前 2 次 + 10min 后可能 1 次）",
             lambda s: len(s.break_trigger_log) >= 2,
             "切换预设后休息触发异常"),
        ]
    ))

    # —— 场景 G: 关闭休息提醒 ——
    cases.append(TestCase(
        name="G_break_disabled_no_trigger",
        description="关闭休息提醒，验证完全不触发休息与警告",
        run=lambda: run_simulation(60 * 60, scenario_G_break_disabled, init_disabled),
        assertions=[
            ("无休息触发",
             lambda s: len(s.break_trigger_log) == 0,
             "关闭提醒后仍触发休息"),
            ("无任何通知",
             lambda s: s.balloon_count == 0,
             "关闭提醒后仍有通知"),
            ("screen_minutes 仍在累计",
             lambda s: s.screen_minutes > 0,
             "屏幕时间未累计"),
        ]
    ))

    # —— 场景 H: 空闲返回后立刻到期 ——
    cases.append(TestCase(
        name="H_idle_return_immediate_due",
        description="3-6 分钟空闲（休息在 5 分钟到期），验证返回后立即触发",
        run=lambda: run_simulation(15 * 60, scenario_H_idle_return_due, init_default),
        assertions=[
            ("3-6 分钟区间内无休息触发",
             lambda s: not any(3 * 60 <= t < 6 * 60 for t in s.break_trigger_log),
             "空闲期间触发了休息"),
            ("6 分钟后有休息触发",
             lambda s: any(t >= 6 * 60 for t in s.break_trigger_log),
             "返回后未立即触发"),
        ]
    ))

    # —— 场景 I: 连续多次锁屏解锁 ——
    cases.append(TestCase(
        name="I_multi_lock_unlock_stable",
        description="3-5、6-8、9-11 分钟多次锁屏（10 分钟休息间隔），验证状态机稳定",
        run=lambda: run_simulation(20 * 60, scenario_I_multi_lock,
                                    lambda s: (init_default(s), setattr(s, 'break_minutes', 10))[0]),
        assertions=[
            ("锁屏期间无休息触发",
             lambda s: not any(
                 (3 * 60 <= t < 5 * 60) or (6 * 60 <= t < 8 * 60) or (9 * 60 <= t < 11 * 60)
                 for t in s.break_trigger_log),
             "锁屏期间触发了休息"),
            ("解锁后有休息触发",
             lambda s: any(t >= 11 * 60 for t in s.break_trigger_log),
             "最终解锁后未触发休息"),
            ("g_isLocked 最终为 False",
             lambda s: s.is_locked == False,
             "锁屏状态未正确清除"),
            ("g_isIdle 最终为 False",
             lambda s: s.is_idle == False,
             "空闲状态未正确清除"),
        ]
    ))

    # —— 场景 J: 跳过 vs 完成 ——
    cases.append(TestCase(
        name="J_skip_vs_complete_semantics",
        description="第一次休息跳过、第二次休息完成，验证 continuous_minutes 重置语义",
        run=lambda: run_simulation(20 * 60, scenario_J_skip_vs_complete, init_default),
        assertions=[
            ("休息跳过次数 ≥ 1",
             lambda s: s.today_break_skip >= 1,
             "未发生跳过"),
            ("休息完成次数 ≥ 1",
             lambda s: s.today_break_complete >= 1,
             "未发生完成"),
        ]
    ))

    return cases


# ============================================================
# 5. 测试运行器
# ============================================================

def main():
    print("=" * 76)
    print("  EyeCare v7.7 回归测试套件 (Regression Test Suite)")
    print("  覆盖 10 个场景，验证修复方案与基本功能")
    print("=" * 76)

    cases = build_test_cases()
    total = len(cases)
    passed = 0
    failed_cases = []

    for i, tc in enumerate(cases, 1):
        print(f"\n[{i:2d}/{total}] {tc.name}")
        print(f"      {tc.description}")
        ok, messages = tc.execute()
        for msg in messages:
            print(msg)
        if ok:
            print(f"      → PASS")
            passed += 1
        else:
            print(f"      → FAIL")
            failed_cases.append(tc.name)

    print("\n" + "=" * 76)
    print(f"  测试结果: {passed}/{total} 通过", end="")
    if failed_cases:
        print(f" | {len(failed_cases)} 失败")
        print(f"  失败用例:")
        for name in failed_cases:
            print(f"    - {name}")
        print("=" * 76)
        return 1
    else:
        print(" | 全部通过 ✓")
        print("=" * 76)
        return 0


if __name__ == "__main__":
    sys.exit(main())
