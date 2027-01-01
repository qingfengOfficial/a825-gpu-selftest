#!/usr/bin/env python3
"""Static acceptance checks for A825GpuSelfTest v4.7 (Test Bench UI redesign: graphite + signal orange palette, 5x3 test slots, single-row 4-column live stats with shrink-to-fit, pulse-wave idle viewport, long-token log wrap; plus v4.6 live partial refresh, v4.5 paint fast path, v4.4 FeelCurve ports, v4.3 repaint isolation, 6 ported scenes, dense layout)."""
import re
import struct
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
errors = []


def check(cond, msg):
    if not cond:
        errors.append(msg)


def text(rel):
    p = ROOT / rel
    if not p.exists():
        errors.append(f"missing file: {rel}")
        return ""
    return p.read_text(encoding="utf-8", errors="replace")


main = text("src/main.cpp")
hlsl = text("src/shaders.hlsl")
readme = text("README.md")
wf = text(".github/workflows/windows-arm64-build.yml")
notices = text("THIRD_PARTY_NOTICES.md")
license_aio = text("LICENSE-AIO.txt")

# main.cpp: version / task table / guard / UI layout / shader wiring
check("A825 GPU 渲染自测 v4.7" in main, "main.cpp missing v4.7 window title")
check("开始 GPU 压力测试与驱动适配性体检 (v4.7)" in main, "main.cpp missing v4.7 start log")
rc = text("app.rc")
check('"FileVersion", "4.7.0.0"' in rc and '"ProductVersion", "4.7.0.0"' in rc, "app.rc FileVersion/ProductVersion is not 4.7.0.0")
check("FILEVERSION 4,7,0,0" in rc and "PRODUCTVERSION 4,7,0,0" in rc, "app.rc fixed FILEVERSION is not 4,7,0,0")

# v4.3: repaint isolation during benchmark runs (fixes PocketNT ~1 FPS and loop stability misjudgement).
for token, msg in [
    ("paintMainWindowNow", "main.cpp missing synchronous boundary paint helper"),
    ("syncStatsCardToTask", "main.cpp missing stats card alignment helper"),
    ("L\"[ui] 测量期间挂起主窗口整窗重绘与周期刷新，每秒仅在性能卡数值区域局部刷新实时数据，任务边界再整窗同步绘制\"", "main.cpp missing repaint-isolation start log"),
    ("L\"[ui] 任务 %d/%d 边界界面刷新=%.0f ms（不计入任务计时与帧耗时）\"", "main.cpp missing boundary paint timing log"),
    ("L\"实时更新\"", "main.cpp missing running stats mark text"),
    ("L\"任务 %d / %d · 测量中\"", "main.cpp missing running task-strip meta text"),
    ("L\"测量中 · 每项结束后刷新界面\"", "main.cpp missing running log-card meta text"),
    ("if (msg.message == WM_PAINT && g_running)", "main loop missing running WM_PAINT discard filter"),
    ("if (w > 0 && h > 0 && !g_running) {", "WM_PAINT handler missing running guard"),
    ("recordUiPaintTime((nowSec() - t0) * 1000.0);", "WM_PAINT handler missing paint timing"),
    ("if (g_main && !g_running) InvalidateRect(g_main, nullptr, FALSE);", "log/header missing running invalidation guard"),
    ("syncStatsCardToTask(g_taskIndex);", "finishAllTests missing final stats alignment"),
    ("if (after - g_taskLastUiTick >= 0.25)", "renderFrame still has periodic strip invalidation", ),
    ("InvalidateRect(g_main, &g_taskStripRect", "renderFrame still invalidates task strip"),
]:
    check(token not in main if msg.startswith("renderFrame still") else token in main, msg)
_rf = main[main.index("static void renderFrame() {"):main.index("// ---------------- UI painting ----------------")]
check("InvalidateRect(g_main" not in _rf, "renderFrame still invalidates main window during runs")
_bt = main[main.index("static void beginTask(int idx) {"):main.index("static void completeTask(bool aborted)")]
check("paintMainWindowNow();" in _bt, "beginTask missing synchronous boundary paint")
check(_bt.index("paintMainWindowNow();") < _bt.index("g_taskStartT = now;"), "beginTask timing starts before boundary paint")
check(_bt.index("paintMainWindowNow();") < _bt.index("resetWindowStats(now);"), "beginTask window stats reset before boundary paint")
check("InvalidateRect(g_main, nullptr, FALSE);" not in _bt, "beginTask still triggers async invalidation")

# v4.2: dense layout for short high-DPI screens + consistent finished/failed states.
for token, msg in [
    ("g_denseLayout", "main.cpp missing dense layout flag"),
    ("bool dense = h < S(620);", "main.cpp missing short-window dense threshold"),
    ("int contentTop = dense ? S(52) :", "main.cpp dense header height missing"),
    ("int maxStats = contentH - stagger - S(70);", "main.cpp missing guaranteed log card reserve"),
    ("int logHead = dense ? S(32) : S(44);", "main.cpp missing dense log header"),
    ("g_testAborted", "main.cpp missing explicit abort flag"),
    ("L\"未通过 · 通过 %d / %d\"", "main.cpp missing failed task-strip meta text"),
    ("mark = L\"未通过\"; markColor = C_RED;", "main.cpp missing failed stats mark"),
    ("bool passed = res.touched && res.passed;", "main.cpp missing per-slot pass state"),
    ("MoveToEx(dc, gx + S(1), gy + S(5), nullptr);", "main.cpp missing passed slot check icon"),
    ("MoveToEx(dc, gx + S(2), gy + S(2), nullptr);", "main.cpp missing failed slot cross icon"),
    ("markColor = C_RED;", "main.cpp missing red failed slot color"),
]:
    check(token in main, msg)

# v4.4: FeelCurve interaction-design ports + adaptive slow-paint motion fallback.
for token, msg in [
    ("kRippleSizePx = 220", "v4.4 missing click-ripple size 220"),
    ("kRippleMs = 320", "v4.4 missing click-ripple duration 320"),
    ("kCopyMorphMs = 280", "v4.4 missing copy-confirmation morph 280"),
    ("kCopyHoldMs = 1200", "v4.4 missing copy-confirmation hold 1200"),
    ("kBorderPeriodSec = 3.0f", "v4.4 missing moving-border period 3s"),
    ("kBorderThicknessPx = 3", "v4.4 missing moving-border thickness 3"),
    ("kBorderCornerPx = 12", "v4.4 missing moving-border corner 12"),
    ("kToastEnterMs = 220", "v4.4 missing toast-exit enter 220"),
    ("kToastExitMs = 190", "v4.4 missing toast-exit exit 190"),
    ("kToastTravelPx = 16", "v4.4 missing toast-exit travel 16"),
    ('static const ULONGLONG kToastDwellMs = 2600;', "v4.4 missing toast-exit hold 2600"),
    ("static bool uiMotionAllowed()", "v4.4 missing unified idle motion gate"),
    ("g_slowUiPaint", "v4.4 missing slow-paint adaptive fallback flag"),
    ("g_lastUiPaintMs", "v4.4 missing paint timing record"),
    ("ms > 75.0", "v4.4 missing slow-paint threshold"),
    ("ms < 35.0", "v4.4 missing slow-paint recovery threshold"),
    ("g_borderPhase", "v4.4 missing moving-border phase state"),
    ("windowIsForeground()", "v4.4 missing background-pause check"),
    ("case WM_ACTIVATE:", "v4.4 missing activation resume handler"),
    ("startClickRippleAt", "v4.4 missing pointer-origin ripple trigger"),
    ("startClickRippleCenter", "v4.4 missing keyboard-center ripple trigger"),
    ("startCopyConfirmation", "v4.4 missing copy confirmation trigger"),
    ("SetTimer(g_main, 3, (UINT)kCopyHoldMs, nullptr)", "v4.4 missing static copy hold timer"),
    ("drawMovingBorder(dc, r, corner)", "v4.4 missing moving border draw call"),
    ("drawButtonRipple(dc, r, id, primary, id == BTN_STOP, corner)", "v4.4 missing ripple draw call"),
    ("L\"[ui] 整窗绘制较慢（上次 %.0f ms，阈值 75 ms），空闲微动效自动切换为静态显示\"", "v4.4 missing slow-paint log line"),
    ("L\"已复制\"", "v4.4 missing copy confirmation label"),
    ("状态条底部 15 段任务进度轨", "v4.4 missing 15-segment status rail"),
    ("if (g_main && !g_running) InvalidateRect(g_main, nullptr, FALSE);", "v4.4 invalidate guard regression"),
]:
    check(token in main, msg)
_gate_tick = main[main.index("static void uiAnimTick() {"):main.index("static Gdiplus::PointF roundRectPoint")]
check("if (!uiMotionAllowed())" in _gate_tick, "uiAnimTick missing unified motion gate")
check("g_running" in _gate_tick, "uiAnimTick missing benchmark guard")
_draw_btn = main[main.index("static void drawButton("):main.index("static COLORREF statusColor()")]
check("bool animate = uiMotionAllowed();" in _draw_btn, "drawButton missing unified motion gate")
check("if (!movingBorderActive()) return;" in main, "drawMovingBorder missing active trigger guard")
check("if (!uiMotionAllowed()) return;" in main, "drawButtonRipple missing motion gate")

# v4.5: high-DPI UI paint fast path (incremental log layout cache + GDI RoundRect + reusable back buffer).
for token, msg in [
    ("struct CachedLogLine", "v4.5 missing incremental log layout cache entry type"),
    ("g_logLayoutLines", "v4.5 missing cached log layout lines"),
    ("g_logLayoutConsumed", "v4.5 missing cached log consumed offset"),
    ("g_logLayoutTextW", "v4.5 missing log layout width key"),
    ("g_logLayoutFont", "v4.5 missing log layout font key"),
    ("g_logLayoutScale", "v4.5 missing log layout DPI key"),
    ("g_logLayoutContentH", "v4.5 missing cached log content height"),
    ("if (end == std::wstring::npos) break;  // wait for the line to be complete", "v4.5 log cache does not wait for complete lines"),
    ("g_logLayoutLines.push_back(std::move(cl));", "v4.5 log cache does not append incremental lines"),
    ("for (const auto& ln : g_logLayoutLines) {", "v4.5 log card does not draw from cached layout"),
    ("static bool gdiRoundFastPath()", "v4.5 missing high-DPI GDI round fast path gate"),
    ("return g_scale >= 2.0f;", "v4.5 GDI fast path gate must use g_scale >= 2.0f"),
    ("static HBITMAP ensurePaintBackBuffer(HDC target, int w, int h)", "v4.5 missing reusable paint back buffer helper"),
    ("if (g_paintBackBmp && g_paintBackW == w && g_paintBackH == h) return g_paintBackBmp;", "v4.5 back buffer not reused when size unchanged"),
    ("HBITMAP bmp = ensurePaintBackBuffer(target, w, h);", "v4.5 paintMain does not use the cached back buffer"),
    ("DeleteObject(g_paintBackBmp);", "v4.5 WM_DESTROY does not free the back buffer"),
    ("L\"[ui] 高 DPI 绘制快速路径：GDI 圆角矩形 + 增量日志布局缓存 + 复用后备缓冲\"", "v4.5 missing high-DPI paint path startup log"),
    ("L\"[ui] 标准 DPI 绘制路径：GDI+ 抗锯齿圆角 + 增量日志布局缓存 + 复用后备缓冲\"", "v4.5 missing standard-DPI paint path startup log"),
]:
    check(token in main, msg)
check(main.count("RoundRect(dc, r.left, r.top, r.right, r.bottom, d, d);") >= 2, "v4.5 GDI fast path missing RoundRect in fillRound/strokeRound")
_paint_main = main[main.index("static void paintMain(HDC target, int w, int h) {"):main.index("// v4.4: 记录整窗 GDI+ 绘制耗时")]
check("DeleteObject(bmp);" not in _paint_main, "v4.5 paintMain still deletes cached back buffer each paint")
check("CreateCompatibleBitmap(target, w, h);" not in _paint_main, "v4.5 paintMain still allocates a bitmap per paint")
_log_card = main[main.index("static void paintLogCard(HDC dc) {"):main.index("static void paintTaskStrip(HDC dc) {")]
check("std::vector<LogDrawLine>" not in _log_card, "v4.5 paintLogCard still rebuilds all log lines per paint")
check(r"g_allLog.find(L'\n', start)" in _log_card, "v4.5 paintLogCard no longer reads log lines")
check("for (size_t start = 0;" not in _log_card, "v4.5 paintLogCard still scans the log from offset 0")

# v4.6: live stats card partial refresh (real-time FPS during measurement, without full-window repaint).
for token, msg in [
    ("static void paintLiveStats();", "v4.6 missing paintLiveStats forward declaration"),
    ("static void paintLiveStats() {", "v4.6 missing paintLiveStats implementation"),
    ("paintLiveStats();", "v4.6 renderFrame does not call paintLiveStats on stat update"),
    ("HDC dc = GetDC(g_main);", "v4.6 paintLiveStats does not draw directly into the window DC"),
    ("FillRect(dc, &vr, bg);", "v4.6 paintLiveStats does not clear value rects before redraw"),
    ("drawStatValue(dc, i, vals[i], vr);", "v4.6 paintLiveStats does not redraw stats values through shared helper"),
    ("L\"实时更新\"", "v4.6 running stats mark text missing"),
]:
    check(token in main, msg)
_live = main[main.index("static void paintLiveStats() {"):main.index("static COLORREF logLineColor(const std::wstring& s)")]
check("StatsGeom sg = computeStatsGeom();" in _live, "v4.7 paintLiveStats does not share stats card geometry")
check("InvalidateRect" not in _live, "v4.6 paintLiveStats must not call InvalidateRect")
check("paintMain" not in _live, "v4.6 paintLiveStats must not call full-window paint")
check("GetDC(g_main)" in _live and "ReleaseDC(g_main, dc)" in _live, "v4.6 paintLiveStats must pair GetDC/ReleaseDC")
_rf_live = main[main.index("static void renderFrame() {"):main.index("// ---------------- UI painting ----------------")]
check(_rf_live.index("paintLiveStats();") > _rf_live.index("g_statFps = fps;"), "v4.6 paintLiveStats called before live stats are updated")

# v4.7: Test Bench UI redesign (graphite + signal orange) with extreme-data hardening.
for token, msg in [
    ("C_INSET = RGB(8, 12, 10)", "v4.7 missing inset surface color"),
    ("C_ACCENT_INK = RGB(16, 21, 16)", "v4.7 missing primary button ink color"),
    ("C_BLUE = RGB(112, 199, 255)", "v4.7 missing live blue accent"),
    ("C_ACCENT = RGB(255, 138, 61)", "v4.7 missing signal orange accent"),
    ("C_HAIRLINE = RGB(30, 42, 35)", "v4.7 missing hairline color"),
    ("g_fontMetricSmall", "v4.7 missing small metric font for overflow fallback"),
    ("struct StatsGeom", "v4.7 missing shared stats geometry struct"),
    ("static StatsGeom computeStatsGeom()", "v4.7 missing computeStatsGeom helper"),
    ("int x1 = left + (totalW * 36) / 100;", "v4.7 stats FPS column not 36%"),
    ("sg.rich = cardH >= S(205);", "v4.7 stats sparkline height rule missing"),
    ("font = g_fontStatValue;", "v4.7 FPS shrink fallback missing"),
    ("font = g_fontMetricSmall;", "v4.7 metric shrink fallback missing"),
    ("if (unitX + unitW <= vr.right) {", "v4.7 unit-drop guard missing"),
    ("static void drawStatValue(", "v4.7 drawStatValue helper missing"),
    ("static int measureTextW(", "v4.7 text measure helper missing"),
    ("int divY = dense ? S(48) : S(74);", "v4.7 compact header divider missing"),
    ("int divY", "v4.7 header divider missing"),
    ("g.DrawLines(&pen, pts, 8);", "v4.7 header pulse logo missing"),
    ("wchar_t num[8];", "v4.7 slot index label missing"),
    ("swprintf_s(num, L\"%02d\", i + 1);", "v4.7 slot zero-padded index missing"),
    ("const int cols = 5;", "v4.7 slot matrix columns missing"),
    ("int cols = 5;", "v4.7 slot matrix columns missing"),
    ("const int rows = (kTestTaskCount + cols - 1) / cols;", "v4.7 slot matrix rows missing"),
    ("L\"渲染舞台 · 待机\"", "v4.7 idle stage caption missing"),
    ("L\"渲染舞台 · 已完成\"", "v4.7 idle stage completed caption missing"),
    ("L\"渲染舞台 · 未通过\"", "v4.7 idle stage failed caption missing"),
    ("L\"渲染舞台 · 已中止\"", "v4.7 idle stage aborted caption missing"),
    ("L\"渲染舞台 · 初始化失败\"", "v4.7 idle stage init-failed caption missing"),
    ("push(.17f,0); push(.22f,1);", "v4.7 idle pass waveform missing"),
    ("push(.30f,0); push(.35f,1);", "v4.7 idle fail waveform missing"),
    ("RGB(37, 52, 43)", "v4.7 pending status rail color missing"),
    ("fillRound(dc, g_logCard, S(14), C_INSET, C_CARD_BORDER);", "v4.7 log card inset surface missing"),
    ("auto wrapOverflowLine = [&](const std::wstring& src) -> std::wstring {", "v4.7 long-token log wrap helper missing"),
    ("std::wstring disp = wrapOverflowLine(ln);", "v4.7 log cache does not wrap overflow lines"),
    ("GetTextExtentPoint32W(dc, trial.c_str(), (int)trial.size(), &sz);", "v4.7 log wrap does not measure real font"),
    ("int btnH = S(dense ? 40 : 46);", "v4.7 button heights missing"),
    ("int smallH = S(dense ? 30 : 36);", "v4.7 quiet button heights missing"),
    ("int statusH = S(dense ? 28 : 34);", "v4.7 status bar heights missing"),
    ("statsH = std::min(S(112), std::max(S(100), maxStats));", "v4.7 dense stats height rule missing"),
    ("L\"[ui] v4.7 界面重设计：石墨+信号橙仪器工作台 · 5×3 测试槽位 · 单行 4 列性能读数 · 脉冲波形待机视图\"", "v4.7 missing redesign startup log"),
]:
    check(token in main, msg)
_v47_log = main[main.index("static void paintLogCard(HDC dc) {"):main.index("static void paintTaskStrip(HDC dc) {")]
check("GetTextExtentPoint32W" in _v47_log and "trial.c_str()" in _v47_log, "v4.7 log wrap missing font measurement")
_v47_strip = main[main.index("static void paintTaskStrip(HDC dc) {"):main.index("// v4.5: keep a single client-sized compatible bitmap")]
check("drawTextIn(dc, num, idxR" in _v47_strip, "v4.7 task strip missing slot number render")
check("MoveToEx(dc, gx + S(1), gy + S(5), nullptr);" in _v47_strip, "v4.7 task strip missing check glyph")
check("MoveToEx(dc, gx + S(2), gy + S(2), nullptr);" in _v47_strip, "v4.7 task strip missing cross glyph")
_v47_stats = main[main.index("static void paintStatsCard(HDC dc) {"):main.index("static void paintLiveStats() {")]
check("const wchar_t* labels[4]" in _v47_stats and "L\"平均帧耗时\"" in _v47_stats and "L\"最慢帧\"" in _v47_stats and "L\"渲染帧数\"" in _v47_stats, "v4.7 stats labels incomplete")
check("drawStatValue(dc, i, vals[i], sg.value[i]);" in _v47_stats, "v4.7 stats card does not use shared value drawing")
check("fillRound(dc, g_logCard, S(14), C_INSET, C_CARD_BORDER);" in main, "v4.7 log card not inset")
# v4.7 README sync
check("v4.7" in readme and "Test Bench" in readme and "5×3 测试槽位" in readme, "README missing v4.7 redesign summary")
check("computeStatsGeom" in readme and "单行 4 列" in readme and "脉冲波形" in readme, "README missing v4.7 stats/idle design notes")
check("硬折行" in readme or "贪心逐字符折行" in readme, "README missing v4.7 long-token log wrap note")
check("design-preview" in readme and "未获明确授权前不编译" in readme, "README missing v4.7 preview/authorization boundary")

# v4.1 UI polish: motion, accessibility, state clarity, and benchmark-safe animation gating.
for token, msg in [
    ("g_animationsEnabled", "main.cpp missing animation preference flag"),
    ("SPI_GETCLIENTAREAANIMATION", "main.cpp missing reduced-motion query"),
    ("WM_SETTINGCHANGE", "main.cpp missing runtime settings change handler"),
    ("settleUiAnimationsForRun()", "main.cpp missing benchmark-safe animation settle"),
    ("SetTimer(g_main, 2, 15, nullptr)", "main.cpp missing lightweight UI easing timer"),
    ("fillRoundAlpha", "main.cpp missing alpha toast helper"),
    ("mixColor", "main.cpp missing color interpolation helper"),
    ("Gdiplus::LineCapRound", "main.cpp missing rounded pass check mark"),
    ("已暂停跟随 · 滚到底恢复", "main.cpp missing log follow-pause state"),
    ("峰值 %.1f FPS", "main.cpp missing FPS peak readout"),
    ("testAborted", "main.cpp missing abort idle state icon"),
    ("PtInRect(&g_logCard, pt)", "main.cpp wheel scroll not limited to log card"),
    ("L\"就绪 · 预览输出 %ux%u\"", "main.cpp missing idle viewport caption"),
]:
    check(token in main, msg)
for scene in ["光线步进", "海洋渲染", "分形灯泡", "深空星云", "太空行星", "霓虹城市"]:
    check(f'L"{scene} · 渲染区 %ux%u' in main, f"main.cpp viewport caption missing {scene}")
for kind in ["TK_RAYMARCH", "TK_OCEAN", "TK_MANDELBULB", "TK_NEBULA", "TK_SPACE", "TK_CITY"]:
    check(kind in main, f"main.cpp missing TaskKind {kind}")
for name in ["光线步进", "海洋渲染", "分形灯泡", "深空星云", "太空行星", "霓虹城市"]:
    check(f'L"{name}"' in main, f"main.cpp missing task name {name}")
check("kTotalGuardSeconds = 240.0" in main, "main.cpp guard is not 240s")
check("totalTaskSeconds()" in main, "main.cpp does not compute total task seconds")
check("约 63 秒" not in main, "main.cpp still contains hardcoded 63 秒")
check("kTestTaskCount] = " not in main and "g_taskResults[16]" in main, "task result array not expanded")
check("int rows = (kTestTaskCount + cols - 1) / cols;" in main, "task strip rows not dynamic")
check("int taskStripH = dense ? S(126) : S(146);" in main, "task strip height not updated for v4.7 slots")
for ps, inc in [
    ("g_psRaymarch", "shaders_ps_raymarch.h"),
    ("g_psOcean", "shaders_ps_ocean.h"),
    ("g_psMandelbulb", "shaders_ps_mandelbulb.h"),
    ("g_psNebula", "shaders_ps_nebula.h"),
    ("g_psSpace", "shaders_ps_space.h"),
    ("g_psCity", "shaders_ps_city.h"),
]:
    check(main.count(ps) >= 4, f"main.cpp shader wiring incomplete for {ps}")
    check(f'#include "{inc}"' in main, f"missing include {inc} for {ps}")
for entry in ["PSRaymarch", "PSOcean", "PSMandelbulb", "PSNebula", "PSSpace", "PSCity"]:
    check(f"CreatePixelShader(g_{entry}Shader" in main, f"missing CreatePixelShader for {entry}")
    check(f"&g_ps{entry[2:]}" in main, f"missing shader handle assignment for {entry}")

# shaders.hlsl: entry points exist exactly once, ported source notice present
for entry in ["PSRaymarch", "PSOcean", "PSMandelbulb", "PSNebula", "PSSpace", "PSCity"]:
    n = len(re.findall(rf"\b{entry}\s*\(\s*VSOut\b", hlsl))
    check(n == 1, f"shaders.hlsl entry {entry} count={n}")
check("The412Banner" in hlsl and "Apache-2.0" in hlsl, "shaders.hlsl missing port attribution")
# Guard against accidental duplicate helper definitions in the single HLSL unit.
funcs = re.findall(r"^\s*(?:float[234]?|void|float2x2)\s+([A-Za-z_]\w*)\s*\(", hlsl, re.M)
dups = sorted({f for f in funcs if funcs.count(f) > 1})
check(not dups, f"duplicate HLSL function names: {dups}")

# README + notices + workflow
check("v4.7" in readme and "v4.6" in readme and "v4.5" in readme and "v4.4" in readme and "v4.3" in readme and "v4.2" in readme and "v4.1" in readme and "v4.0" in readme and "15 项" in readme and "111" in readme, "README v4.6/v4.5 summary incomplete")
check("日志布局缓存" in readme and "GDI" in readme and "RoundRect" in readme and "后备缓冲" in readme, "README missing v4.5 paint fast path details")
check("FeelCurve" in readme and "click-ripple" in readme and "copy-confirmation" in readme and "moving-border-button" in readme and "toast-exit" in readme, "README missing FeelCurve effect ports")
check("整窗绘制" in readme and "75 ms" in readme, "README missing adaptive slow-paint fallback note")
check("测量期挂起主窗口重绘" in readme or "运行期挂起主窗口重绘" in readme or "测量期间挂起主窗口重绘" in readme, "README missing repaint isolation note")
check("局部刷新" in readme and "实时更新" in readme, "README missing v4.6 live stats partial refresh note")
check("[ui]" in readme, "README missing [ui] boundary paint log note")
check("SPI_GETCLIENTAREAANIMATION" in readme, "README missing reduced-motion / benchmark guard note")
check("AIO-Graphics-Test" in readme and "Apache-2.0" in readme, "README missing third-party attribution")
check("AIO-Graphics-Test" in notices and "Apache License" in license_aio, "notices/LICENSE-AIO incomplete")
for entry in ["PSRaymarch", "PSOcean", "PSMandelbulb", "PSNebula", "PSSpace", "PSCity"]:
    check(f"/E {entry} " in wf, f"workflow missing fxc entry {entry}")
for hdr in ["shaders_ps_raymarch.h", "shaders_ps_ocean.h", "shaders_ps_mandelbulb.h",
            "shaders_ps_nebula.h", "shaders_ps_space.h", "shaders_ps_city.h"]:
    check(hdr in wf, f"workflow missing header {hdr}")
check("THIRD_PARTY_NOTICES.md" in wf and "LICENSE-AIO.txt" in wf, "workflow package missing notices")

# Optional artifact checks when built files are present next to project root.
def check_artifacts():
    zpath = ROOT / "A825GpuSelfTest-win-arm64.zip"
    epath = ROOT / "A825GpuSelfTest.exe"
    if not zpath.exists() or not epath.exists():
        print("NOTE: built artifacts not present; skipped PE/zip checks")
        return
    data = epath.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    check(machine == 0xAA64, f"PE machine not ARM64: 0x{machine:04X}")
    with zipfile.ZipFile(zpath) as z:
        names = set(z.namelist())
        for need in ["A825GpuSelfTest.exe", "README.md", "THIRD_PARTY_NOTICES.md", "LICENSE-AIO.txt"]:
            check(need in names, f"zip missing {need}")
    sums = ROOT / "SHA256SUMS.txt"
    if sums.exists():
        import hashlib
        got = {}
        for line in sums.read_text().splitlines():
            if "  " in line:
                h, n = line.split("  ", 1)
                got[n.strip()] = h.strip()
        for fn in ["A825GpuSelfTest-win-arm64.zip", "A825GpuSelfTest.exe"]:
            p = ROOT / fn
            if p.exists():
                actual = hashlib.sha256(p.read_bytes()).hexdigest()
                check(got.get(fn) == actual, f"SHA256 mismatch for {fn}")

if "--artifacts" in sys.argv:
    check_artifacts()

if errors:
    print("VERIFY FAILED:")
    for e in errors:
        print(" -", e)
    sys.exit(1)
print("VERIFY OK: A825GpuSelfTest v4.7 source checks passed")
