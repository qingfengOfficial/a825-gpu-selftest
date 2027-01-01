#!/usr/bin/env python3
"""Static acceptance checks for A825GpuSelfTest v4.10 (three-lane phase task sequence: 基础/压力/场景 lanes with two-line step cells carrying index + name + state glyph and explicit state word + seconds, lane frame/gutter rules only, phase totals; plus v4.9 instrument info panel, v4.8 single-panel shell, v4.7 extreme-data hardening, v4.6 live partial refresh, v4.5 paint fast path, v4.4 FeelCurve ports, v4.3 repaint isolation, 6 ported scenes, dense layout)."""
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
check("A825 GPU 渲染自测 v4.10" in main, "main.cpp missing v4.10 window title")
check("开始 GPU 压力测试与驱动适配性体检 (v4.10)" in main, "main.cpp missing v4.10 start log")
rc = text("app.rc")
check('"FileVersion", "4.10.0.0"' in rc and '"ProductVersion", "4.10.0.0"' in rc, "app.rc FileVersion/ProductVersion is not 4.10.0.0")
check("FILEVERSION 4,10,0,0" in rc and "PRODUCTVERSION 4,10,0,0" in rc, "app.rc fixed FILEVERSION is not 4,10,0,0")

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
    ("int headerH = dense ? S(46) : S(64);", "main.cpp dense header height missing"),
    ("g_railRect = {railX, headerH, w, h};", "main.cpp missing full-bleed rail rect"),
    ("int logHead = dense ? S(26) : S(28);", "main.cpp missing compressed log header"),
    ("g_logBodyRect = {innerL, y + logHead, innerR, g_logCard.bottom - S(2)};", "main.cpp missing log body geometry"),
    ("g_testAborted", "main.cpp missing explicit abort flag"),
    ("L\"未通过 · 通过 %d / %d\"", "main.cpp missing failed task-strip meta text"),
    ("mark = L\"未通过\"; markColor = C_RED;", "main.cpp missing failed stats mark"),
    ("bool passed = res.touched && res.passed;", "main.cpp missing per-slot pass state"),
    ("MoveToEx(dc, gx2 + S(1), gy2 + S(5), nullptr);", "main.cpp missing passed slot check icon"),
    ("MoveToEx(dc, gx2 + S(2), gy2 + S(2), nullptr);", "main.cpp missing failed slot cross icon"),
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
    ("kBorderCornerPx = 10", "v4.4 missing moving-border corner 10"),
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
    ("drawStatValue(dc, i, vals[i], vr, sg.unitColW);", "v4.6 paintLiveStats does not redraw stats values through shared helper"),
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

# v4.7: extreme-data hardening carried into v4.8 (shrink-to-fit values, unit drop guard,
# pulse-wave idle viewport, long-token log wrap, 5x3 task matrix).
for token, msg in [
    ("C_ACCENT_INK = RGB(16, 21, 16)", "v4.7 missing primary button ink color"),
    ("C_BLUE = RGB(112, 199, 255)", "v4.7 missing live blue accent"),
    ("C_ACCENT = RGB(255, 138, 61)", "v4.7 missing signal orange accent"),
    ("g_fontMetricSmall", "v4.7 missing small metric font for overflow fallback"),
    ("struct StatsGeom", "v4.7 missing shared stats geometry struct"),
    ("static StatsGeom computeStatsGeom()", "v4.7 missing computeStatsGeom helper"),
    ("HFONT font = (idx == 0) ? g_fontStatValue : g_fontMetric;", "v4.7 FPS primary font missing"),
    ("HFONT alt = (idx == 0) ? g_fontMetric : g_fontMetricSmall;", "v4.7 metric shrink fallback missing"),
    ("bool showUnit = (vw <= availW);", "v4.7 unit-drop guard missing"),
    ("static void drawStatValue(", "v4.7 drawStatValue helper missing"),
    ("static int measureTextW(", "v4.7 text measure helper missing"),
    ("g.DrawLines(&pen, pts, 8);", "v4.7 header pulse logo missing"),
    ("wchar_t num[8];", "v4.7 slot index label missing"),
    ("swprintf_s(num, L\"%02d\", i + 1);", "v4.7 slot zero-padded index missing"),
    ("L\"渲染舞台 · 待机\"", "v4.7 idle stage caption missing"),
    ("L\"渲染舞台 · 已完成\"", "v4.7 idle stage completed caption missing"),
    ("L\"渲染舞台 · 未通过\"", "v4.7 idle stage failed caption missing"),
    ("L\"渲染舞台 · 已中止\"", "v4.7 idle stage aborted caption missing"),
    ("L\"渲染舞台 · 初始化失败\"", "v4.7 idle stage init-failed caption missing"),
    ("push(.17f,0); push(.22f,1);", "v4.7 idle pass waveform missing"),
    ("push(.30f,0); push(.35f,1);", "v4.7 idle fail waveform missing"),
    ("auto wrapOverflowLine = [&](const std::wstring& src) -> std::wstring {", "v4.7 long-token log wrap helper missing"),
    ("std::wstring disp = wrapOverflowLine(ln);", "v4.7 log cache does not wrap overflow lines"),
    ("GetTextExtentPoint32W(dc, trial.c_str(), (int)trial.size(), &sz);", "v4.7 log wrap does not measure real font"),
]:
    check(token in main, msg)

# v4.8: Test Bench second pass — single-panel instrument shell (no nested cards).
for token, msg in [
    ("C_RAIL = RGB(13, 20, 16)", "v4.8 missing telemetry rail surface color"),
    ("C_STAGE = RGB(5, 8, 6)", "v4.8 missing stage viewport color"),
    ("C_TEXT2 = RGB(214, 227, 217)", "v4.8 missing secondary text color"),
    ("C_FAINT = RGB(92, 113, 99)", "v4.8 missing faint text color"),
    ("C_MATRIX_LINE = RGB(24, 36, 29)", "v4.8 missing flat matrix grid color"),
    ("C_LINE_STRONG = RGB(38, 54, 44)", "v4.8 missing adapter pill border color"),
    ("C_HAIRLINE = RGB(28, 41, 33)", "v4.8 hairline color out of sync"),
    ("g_railRect", "v4.8 missing full-bleed rail rect"),
    ("g_stageFrameRect", "v4.8 missing stage frame rect"),
    ("static void drawSignalDot(HDC dc, int cx, int cy, COLORREF col, COLORREF surface)", "v4.8 missing shared signal dot helper"),
    ("int headerH = dense ? S(46) : S(64);", "v4.8 header height missing"),
    ("int railW = dense ? S(360) : S(392);", "v4.8 rail width rule missing"),
    ("int innerL = railX + (dense ? S(14) : S(18));", "v4.8 rail inner padding missing"),
    ("int headerH = S(dense ? 18 : 20);", "v4.8 stats header height missing"),
    ("int fpsH = S(dense ? 30 : 34);", "v4.8 primary readout row height missing"),
    ("int secH = S(dense ? 21 : 23);", "v4.8 secondary readout row height missing"),
    ("sg.labelW = S(dense ? 76 : 86);", "v4.8 label column width missing"),
    ("sg.unitColW = S(dense ? 38 : 42);", "v4.8 unit column width missing"),
    ("sg.ruleY[i] = y;", "v4.8 readout row rules missing"),
    ("sg.rich = (g_statsCard.bottom - g_statsCard.top) >= S(200);", "v4.8 sparkline height gate missing"),
    ("drawStatValue(dc, 0, b1, sg.value[0], sg.unitColW);", "v4.8 FPS not drawn through shared value helper"),
    ("const wchar_t* labels[4] = {L\"帧率\", L\"平均帧耗时\", L\"最慢帧\", L\"渲染帧数\"};", "v4.8 metric labels incomplete"),
    ("drawStatValue(dc, i + 1, vals[i], sg.value[i + 1], sg.unitColW);", "v4.8 secondary metrics not drawn through shared helper"),
    ("FillRect(dc, &vr, bg);", "v4.8 live refresh does not clear value+unit rect"),
    ("HBRUSH bg = CreateSolidBrush(C_RAIL);", "v4.8 live refresh does not use rail surface color"),
    ("L\"任务序列\"", "v4.8 task matrix title missing"),
    ("L\"实时渲染预览\"", "v4.8 stage caption missing"),
    ("L\"空格 启停\"", "v4.8 status hint missing"),
    ("int taskH = dense ? S(138) : S(164);", "v4.10 task strip height missing"),
    ("int stageHeadH = dense ? S(30) : S(34);", "v4.8 stage header height missing"),
    ("int btnH = S(dense ? 34 : 40);", "v4.9 transport button height missing"),
    ("g_rectStart = {innerL, footerTop, innerL + primW, contentBottom};", "v4.9 primary transport slot missing"),
    ("g_rectStop = g_rectStart;", "v4.9 Start/Stop do not share the transport slot"),
    ("int statusH = S(dense ? 32 : 36);", "v4.9 status row height missing"),
    ("statsH = S(116);", "v4.9 dense stats height missing"),
    ("statsH = (railContentH < S(660)) ? S(136) : S(232);", "v4.9 normal stats height rule missing"),
    ("fillRound(dc, g_stageFrameRect, S(6), C_STAGE, C_HAIRLINE);", "v4.8 stage frame missing"),
    ("RGB(28, 42, 34)", "v4.8 pending status rail color missing"),
    ("L\"[ui] v4.8 界面再设计：单面板仪器台 · 满幅遥测栏（主 FPS + 3 列副读数）· 扁平 5×3 任务矩阵 · 主次按钮层级 · 发丝线分区\"", "v4.8 missing redesign startup log"),
    ("L\"[ui] v4.9 信息面板再设计：遥测读数表（标签/右对齐数值/单位列）· 带坐标帧率记录图 · 底部传输栏（开始/停止同位切换）· 测量区与日志连续排布\"", "v4.9 missing info panel startup log"),
    ("L\"[ui] v4.10 任务序列再设计：三阶段程序带（基础/压力/场景）· 双行步骤单元（名称+状态+时长）· 阶段时长汇总\"", "v4.10 missing task sequence startup log"),
]:
    check(token in main, msg)
# Single-panel shell: the old nested card fills must be gone.
for stale, msg in [
    ("fillRound(dc, g_canvasCard,", "v4.8 stale rounded canvas card fill still present"),
    ("fillRound(dc, g_statsCard,", "v4.8 stale rounded stats card fill still present"),
    ("fillRound(dc, g_logCard,", "v4.8 stale rounded log card fill still present"),
    ("fillRound(dc, g_statusRect,", "v4.8 stale rounded status card fill still present"),
    ("int x1 = left + (totalW * 36) / 100;", "v4.8 stale 4-column stats layout still present"),
    ("int heroH = S(dense ? 44 : 50);", "v4.9 stale hero FPS row still present"),
    ("int colW = totalW / 3;", "v4.9 stale 3-column secondary metrics still present"),
    ("int smallW = (innerR - innerL - gapS * 2) / 3;", "v4.9 stale 3-up control row still present"),
    ("const int cols = 5;", "v4.10 stale 5x3 task matrix cols still present"),
    ("int matrixTop = headTop + headH + S(dense ? 4 : 5);", "v4.10 stale 5x3 task matrix top still present"),
    ("auto cellRect = [&](int i, bool trimRight, bool trimBottom) -> RECT {", "v4.10 stale 5x3 task matrix cell helper still present"),
]:
    check(stale not in main, msg)
_v48_log = main[main.index("static void paintLogCard(HDC dc) {"):main.index("static void paintTaskStrip(HDC dc) {")]
check("GetTextExtentPoint32W" in _v48_log and "trial.c_str()" in _v48_log, "v4.7 log wrap missing font measurement")
_v48_strip = main[main.index("static void paintTaskStrip(HDC dc) {"):main.index("// v4.5: keep a single client-sized compatible bitmap")]
check("drawTextIn(dc, num, idxR" in _v48_strip, "v4.10 task sequence missing index render")
check("MoveToEx(dc, gx2 + S(1), gy2 + S(5), nullptr);" in _v48_strip, "v4.10 task sequence missing check glyph")
check("MoveToEx(dc, gx2 + S(2), gy2 + S(2), nullptr);" in _v48_strip, "v4.10 task sequence missing cross glyph")
check("fillRound(" not in _v48_strip, "v4.10 task sequence still draws rounded chips")
_v48_stats = main[main.index("static void paintStatsCard(HDC dc) {"):main.index("static void paintLiveStats() {")]
check("drawStatValue(dc, 0, b1, sg.value[0], sg.unitColW);" in _v48_stats and "drawStatValue(dc, i + 1, vals[i], sg.value[i + 1], sg.unitColW);" in _v48_stats, "v4.8 stats card does not use shared value drawing")
check("L\"实时遥测\"" in _v48_stats and "paintStatsChart(dc, sg);" in _v48_stats, "v4.9 telemetry header or chart call missing")
check("fillRound(" not in _v48_stats, "v4.8 stats section still fills a rounded card")
_v48_main = main[main.index("static void paintMain(HDC target, int w, int h) {"):main.index("// v4.4: 记录整窗 GDI+ 绘制耗时")]
check("FillRect(dc, &g_railRect, railB);" in _v48_main, "v4.8 paintMain missing full-bleed rail background")
check("fillHairline(dc, 0, headerH, w, headerH + lw, C_HAIRLINE);" in _v48_main, "v4.8 paintMain missing full-width header rule")
check("fillRound(dc, g_stageFrameRect, S(6), C_STAGE, C_HAIRLINE);" in _v48_main, "v4.8 paintMain missing stage frame")
# v4.9: instrument info panel — readout table, real-axis strip chart, bottom transport footer.
_v49_chart = main[main.index("static void paintFpsChart(HDC dc, const StatsGeom& sg)"):main.index("static StatsGeom computeStatsGeom()")]
for token, msg in [
    ("static float niceFpsScale(float peak)", "v4.9 chart scale helper missing"),
    ("static void paintFpsChart(HDC dc, const StatsGeom& sg)", "v4.9 strip chart implementation missing"),
    ("L\"-60s\"", "v4.9 chart -60s label missing"),
    ("L\"-30s\"", "v4.9 chart -30s label missing"),
    ("L\"现在\"", "v4.9 chart now label missing"),
    ("L\"开始测试后记录帧率\"", "v4.9 chart empty hint missing"),
    ("L\"帧率记录\"", "v4.9 chart block title missing"),
    ("L\"近 60 秒 · 等待采样\"", "v4.9 chart waiting meta missing"),
    ("峰值 %.1f FPS · 近 60 秒", "v4.9 chart peak meta missing"),
    ("g_fontStatValue", "v4.9 primary readout font missing"),
    ("sg.tableTop", "v4.9 readout table top missing"),
    ("DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS", "v4.9 readout value is not right aligned"),
    ("int unitX = vr.right - unitColW + S(6);", "v4.9 fixed unit column x missing"),
]:
    check(token in main or token in main[main.index("static void paintStatsChart"):main.index("static void paintLiveStats")], msg)
check("paintStatsChart(dc, sg);" in main[main.index("static void paintLiveStats() {"):main.index("static COLORREF logLineColor")], "v4.9 live refresh does not redraw the strip chart")
check("FillRect(dc, &cr, bg);" in main[main.index("static void paintLiveStats() {"):main.index("static COLORREF logLineColor")], "v4.9 live refresh does not clear chart block")
_live2 = main[main.index("static void paintLiveStats() {"):main.index("static COLORREF logLineColor")]
check("InvalidateRect" not in _live2 and "paintMain" not in _live2, "v4.9 live refresh must not call InvalidateRect or paintMain")
check("if (isButtonEnabled(BTN_START) && PtInRect(&g_rectStart, pt)) return BTN_START;" in main and "if (isButtonEnabled(BTN_STOP) && PtInRect(&g_rectStop, pt)) return BTN_STOP;" in main, "v4.9 transport hit test does not respect enabled slot")
check("else if (primary && id == BTN_STOP)" in main, "v4.9 running Stop primary style missing")
check("drawButton(dc, g_rectStop, L\"停止测试\", BTN_STOP, true);" in main, "v4.9 running Stop not drawn as primary")
check("drawButton(dc, g_rectStart, L\"开始测试\", BTN_START, true);" in main, "v4.9 idle Start not drawn in transport slot")
for stale, msg in [
    ("g_fontHero", "v4.9 stale 42px hero font reference present"),
    ("paintFpsSparkline", "v4.9 stale sparkline function present"),
    ("L\"峰值 %", "v4.9 stray hero peak text present"),
]:
    if stale == "L\"峰值 %":
        continue
    check(stale not in main, msg)
_v49_main = main[main.index("static void paintMain(HDC target, int w, int h) {"):main.index("// v4.4: 记录整窗 GDI+ 绘制耗时")]
check(_v49_main.index("paintStatsCard(dc);") < _v49_main.index("paintLogCard(dc);") < _v49_main.index("drawButton(dc, g_rectStop"), "v4.9 rail order is not telemetry -> log -> footer")
# v4.10: task sequence as three phase lanes (基础 01-03 / 压力 04-09 / 场景 10-15).
_v410_strip = main[main.index("static void paintTaskStrip(HDC dc) {"):main.index("// v4.5: keep a single client-sized compatible bitmap")]
for token, msg in [
    ("struct PhaseDef { const wchar_t* name; int first; int count; };", "v4.10 missing phase definition type"),
    ("{L\"基础\", 0, 3}", "v4.10 基础 lane definition missing"),
    ("{L\"压力\", 3, 6}", "v4.10 压力 lane definition missing"),
    ("{L\"场景\", 9, 6}", "v4.10 场景 lane definition missing"),
    ("int lanesTop = headTop + headH + S(dense ? 4 : 5);", "v4.10 lanes top geometry missing"),
    ("int laneTop = innerTop + (p * usable) / 3 + p * lw;", "v4.10 lane rows not distributed"),
    ("int gutterW = S(dense ? 46 : 56);", "v4.10 phase gutter width missing"),
    ("int cellW = (areaR - areaL - gapX * (count - 1)) / count;", "v4.10 per-lane cell width missing"),
    ("int phaseSecs = 0;", "v4.10 phase seconds total missing"),
    ("swprintf_s(secText, L\"%ds\", phaseSecs);", "v4.10 phase seconds render missing"),
    ("const wchar_t* stateText = L\"待测\";", "v4.10 pending state word missing"),
    ("stateText = L\"运行中\";", "v4.10 active state word missing"),
    ("stateText = L\"通过\";", "v4.10 passed state word missing"),
    ("stateText = L\"未通过\";", "v4.10 failed state word missing"),
    ("RECT l1 = {content.left, cy, content.right, cy + line1H};", "v4.10 two-line step cell line 1 missing"),
    ("RECT l2 = {content.left, cy + line1H + lineGap, content.right, cy + textBlockH};", "v4.10 two-line step cell line 2 missing"),
    ("drawTextIn(dc, stateText, stateR, stateCol, g_fontMicroUI,", "v4.10 state word not drawn through micro UI font"),
    ("drawTextIn(dc, durText, durR, durCol, g_fontMicroMono,", "v4.10 per-task seconds not drawn"),
    ("fillHairline(dc, gutterR, innerTop, gutterR + lw, innerBottom, C_MATRIX_LINE);", "v4.10 vertical gutter rule missing"),
]:
    check(token in _v410_strip, msg)
check("g_fontMicroUI = make(S(10), 600, L\"Microsoft YaHei UI\");" in main, "v4.10 micro UI font not created")
check("g_fontMicroMono = make(S(10), 600, L\"Consolas\");" in main, "v4.10 micro mono font not created")
check(main.count("DeleteObject(g_fontMicroUI)") >= 2 and main.count("DeleteObject(g_fontMicroMono)") >= 2, "v4.10 micro fonts not released")
check("g_taskIndex == i;" in _v410_strip and "res.touched && res.passed" in _v410_strip, "v4.10 lane cells do not read task state")
check("mixColor(C_BG, C_BLUE, 0.115f)" in _v410_strip, "v4.10 active cell tint missing")
check("mixColor(C_BG, C_GREEN, 0.055f)" in _v410_strip, "v4.10 passed cell tint missing")
check("mixColor(C_BG, C_RED, 0.075f)" in _v410_strip, "v4.10 failed cell tint missing")
# v4.8/v4.9 README sync
check("v4.10" in readme and "v4.9" in readme and "v4.8" in readme and "v4.7" in readme and "Test Bench" in readme, "README missing v4.10/v4.9/v4.8/v4.7 redesign summary")
check("单面板" in readme and "满幅遥测栏" in readme and "扁平 5×3" in readme, "README missing v4.8 single-panel design notes")
check("computeStatsGeom" in readme and "主 FPS" in readme and "脉冲波形" in readme, "README missing v4.8 stats/idle design notes")
check("遥测读数表" in readme and "帧率记录" in readme and "传输栏" in readme, "README missing v4.9 info panel design notes")
check("三阶段程序带" in readme and "基础" in readme and "双行步骤单元" in readme, "README missing v4.10 task sequence design notes")
check("硬折行" in readme or "贪心逐字符折行" in readme, "README missing v4.7 long-token log wrap note")
check("design-preview" in readme and "未获明确授权前不编译" in readme, "README missing preview/authorization boundary")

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
check("int taskH = dense ? S(138) : S(164);" in main, "task strip height not updated for v4.10 lanes")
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
check("v4.10" in readme and "v4.9" in readme and "v4.8" in readme and "v4.7" in readme and "v4.6" in readme and "v4.5" in readme and "v4.4" in readme and "v4.3" in readme and "v4.2" in readme and "v4.1" in readme and "v4.0" in readme and "15 项" in readme and "111" in readme, "README version summary incomplete")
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
print("VERIFY OK: A825GpuSelfTest v4.10 source checks passed")
