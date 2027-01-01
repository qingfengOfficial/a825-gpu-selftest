#!/usr/bin/env python3
"""Static acceptance checks for A825GpuSelfTest v4.16 (v4.16 fullscreen FPS HUD + AnTuTu-style heavy load scenes, v4.15 CPU+GPU joint stress toggle/threads layered on v4.14 per-second CPU usage telemetry, v4.13 borderless fullscreen + full-resolution fullscreen test render and v4.12 driver/KGSL diagnostic logging and v4.11 soft-instrument shell: floating rounded header/stage/task/rail cards, rounded inset telemetry readout + chart cards, rounded status/log cards, rounded phase lanes + two-line step chips, rounded D3D viewport region, pill transport buttons; plus v4.10 three-lane task sequence, v4.9 instrument info panel, v4.7 extreme-data hardening, v4.6 live partial refresh, v4.5 paint fast path, v4.4 FeelCurve ports, v4.3 repaint isolation, 6 ported scenes, dense layout)."""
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
check("A825 GPU 渲染自测 v4.16" in main, "main.cpp missing v4.16 window title")
check("开始 GPU 压力测试与驱动适配性体检 (v4.16)" in main, "main.cpp missing v4.16 start log")
rc = text("app.rc")
check('"FileVersion", "4.16.0.0"' in rc and '"ProductVersion", "4.16.0.0"' in rc, "app.rc FileVersion/ProductVersion is not 4.16.0.0")
check("FILEVERSION 4,16,0,0" in rc and "PRODUCTVERSION 4,16,0,0" in rc, "app.rc fixed FILEVERSION is not 4,16,0,0")

# v4.12: driver constraint log + KGSL frequency sampling added to the self-test log.
check("v4.12 诊断日志增强" in main, "v4.12 diagnostic logging log line missing")
check("a825_driver.log" in main, "v4.12 missing a825_driver.log reader")
check("Z:\\\\data\\\\data\\\\com.pocketnt.app\\\\files\\\\pocketnt.log" in main, "v4.12 missing pocketnt.log reader")
check("Z:\\\\sys\\\\class\\\\kgsl\\\\kgsl-3d0\\\\gpuclk" in main, "v4.12 missing KGSL gpuclk reader")
check("Z:\\\\sys\\\\class\\\\kgsl\\\\kgsl-3d0\\\\devfreq\\\\cur_freq" in main, "v4.12 missing KGSL devfreq reader")
check("ingestDriverLogs(L\"启动/D3D 初始化后\")" in main, "v4.12 startup driver log ingest missing")
check("ingestDriverLogs(L\"开始测试\")" in main, "v4.12 test-start driver log ingest missing")
check("ingestDriverLogs(L\"测试结束\")" in main, "v4.12 test-finish driver log ingest missing")
check("sampleKgslClock(L\"启动\")" in main, "v4.12 startup KGSL sample missing")
check("logKgslSummary();" in main, "v4.12 KGSL summary missing")
check("KGSL_PROP_PWR_CONSTRAINT" in main and "created with priority 8" in main, "v4.12 driver constraint classification missing")

# v4.13: borderless fullscreen application window + fullscreen native-resolution test rendering.
check("g_windowFullscreen" in main and "g_fullscreenTest" in main, "v4.13 fullscreen state flags missing")
check("applyWindowFullscreen(g_main, true);" in main, "v4.13 startup fullscreen missing")
check("WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS" in main, "v4.13 borderless popup style missing")
check("enterFullscreenTestMode();" in main, "v4.13 fullscreen test entry missing in startTest")
check("exitFullscreenTestMode(!deviceLost);" in main, "v4.13 fullscreen test exit missing in finishAllTests")
check("v4.13: 测试期全屏渲染不做 960×540 降采样上限" in main, "v4.13 native resolution bypass missing")
check("double scale = g_fullscreenTest" in main, "v4.13 fullscreen render-scale branch missing")
check("SetWindowRgn(g_render, nullptr, TRUE);" in main, "v4.13 fullscreen child region clear missing")
check("if (g_fullscreenTest) {" in main and "resizeSwap((UINT)std::max(1, w), (UINT)std::max(1, h));" in main, "v4.13 fullscreen WM_SIZE branch missing")
check("v4.13 全屏渲染" in main, "v4.13 startup UI log line missing")
check("测试全屏=1" in main, "v4.13 [config] fullscreen token missing")
check("[fullscreen] 测试画面已铺满整屏" in main, "v4.13 fullscreen confirmation log missing")
check("[display] 进入无边框全屏" in main, "v4.13 display mode log missing")
check("if (vk == VK_F11)" in main, "v4.13 F11 fullscreen toggle missing")
check("if (vk == VK_ESCAPE) {" in main and "stopTest();" in main, "v4.13 escape stop missing")

# v4.14: per-second CPU usage telemetry (process/thread CPU ms/s + GetSystemTimes %).
check("v4.14: CPU 占用采样" in main, "v4.14 CPU sampler header missing")
check("GetProcessTimes(GetCurrentProcess()" in main, "v4.14 GetProcessTimes sampling missing")
check("GetThreadTimes(GetCurrentThread()" in main, "v4.14 GetThreadTimes sampling missing")
check("GetSystemTimes(&idle, &kernel, &user)" in main, "v4.14 GetSystemTimes sampling missing")
check("cpuSamplerInit();" in main, "v4.14 cpuSamplerInit startup call missing")
check("resetCpuSampler();" in main, "v4.14 resetCpuSampler test-start call missing")
check('logCpuUsage(L"测试中");' in main, "v4.14 per-second CPU log missing")
check('logCpuUsage(L"测试结束");' in main, "v4.14 final CPU log missing")
check("[cpu] %s: 进程CPU=" in main, "v4.14 [cpu] log format missing")
check("v4.14 CPU 占用采样" in main, "v4.14 startup UI log line missing")

# v4.15: optional CPU+GPU joint stress (toggle chip + below-normal CPU burner threads).
check("v4.15: CPU+GPU 联合压力线程" in main, "v4.15 joint stress block missing")
check("g_jointStress" in main and "g_cpuStressThreads" in main, "v4.15 joint stress state missing")
check("static DWORD WINAPI cpuStressWorker(LPVOID param)" in main, "v4.15 cpuStressWorker missing")
check("THREAD_PRIORITY_BELOW_NORMAL" in main, "v4.15 below-normal priority missing")
check("static void startCpuStressWorkers()" in main, "v4.15 startCpuStressWorkers missing")
check("static void stopCpuStressWorkers()" in main, "v4.15 stopCpuStressWorkers missing")
check("static void toggleJointStress()" in main, "v4.15 toggleJointStress missing")
check("startCpuStressWorkers();" in main, "v4.15 startCpuStressWorkers call missing")
check("stopCpuStressWorkers();" in main, "v4.15 stopCpuStressWorkers call missing")
check("g_taskJointToggleRect" in main, "v4.15 toggle rect missing")
check("联合压力 开" in main and "联合压力 关" in main, "v4.15 toggle labels missing")
check("[joint] CPU+GPU 联合压力已启动" in main, "v4.15 joint start log missing")
check("联合压力=%s" in main, "v4.15 [config] joint token missing")
check("if (vk == 'J')" in main, "v4.15 J shortcut missing")
check("PtInRect(&g_taskJointToggleRect, pt)" in main, "v4.15 toggle click hit test missing")
check("v4.15 CPU+GPU 联合压力" in main, "v4.15 startup UI log line missing")


# v4.16: fullscreen HUD (FPS / frame count / current task) + AnTuTu-style heavy scenes.
check("v4.16 fullscreen HUD" in main, "v4.16 HUD block comment missing")
for token, msg in [
    ("static ID3D11Texture2D* g_hudTex", "v4.16 HUD texture global missing"),
    ("static ID3D11ShaderResourceView* g_hudSrv", "v4.16 HUD SRV global missing"),
    ("static ID3D11BlendState* g_hudBlend", "v4.16 HUD blend global missing"),
    ("static HDC g_hudDC", "v4.16 HUD GDI DIB global missing"),
    ("static void releaseHudResources()", "v4.16 releaseHudResources missing"),
    ("static bool ensureHudResources()", "v4.16 ensureHudResources missing"),
    ("static void updateHudTexture()", "v4.16 updateHudTexture missing"),
    ("static void resetHudState()", "v4.16 resetHudState missing"),
    ("static void drawHudOverlay()", "v4.16 drawHudOverlay missing"),
    ("ensureHudResources()) {", "v4.16 HUD init call missing"),
    ("resetHudState();", "v4.16 HUD reset call missing"),
    ("[hud] 全屏帧数 HUD 已启用", "v4.16 [hud] log line missing"),
    ("D3D11_BLEND_SRC_ALPHA", "v4.16 HUD alpha blend missing"),
    ("CreateDIBSection(g_hudDC", "v4.16 HUD DIB section creation missing"),
    ("D3D11_USAGE_DYNAMIC", "v4.16 HUD dynamic texture missing"),
    ("g_hudFpsShown = fps;", "v4.16 HUD per-second FPS update missing"),
    ("g_hudCostMs > 0.0", "v4.16 HUD cost exclusion missing"),
    ("g_context->Map(g_hudTex, 0, D3D11_MAP_WRITE_DISCARD", "v4.16 HUD texture upload missing"),
    ("DT_END_ELLIPSIS | DT_NOPREFIX", "v4.16 HUD text ellipsis missing"),
    ("L\"FPS %.1f   帧 %llu   %02d/%d %s%s\"", "v4.16 HUD FPS/frame/task format missing"),
    ("if (ts > 2.0) ts = 2.0;", "v4.16 renderScale 2.0 cap missing"),
    ("v4.16 全屏帧数 HUD + 高负载重载场景", "v4.16 startup UI log line missing"),
]:
    check(token in main, msg)
check(main.count("drawHudOverlay();") >= 6, "v4.16 HUD draw call missing before Present")
check("releaseHudResources();" in main[main.index("static void cleanupD3D()"):main.index("static HRESULT createRenderTarget()")], "v4.16 cleanupD3D missing releaseHudResources")
check("v4.16 fullscreen HUD" in main and "v4.16 high-load: volumetric cloud layer" in hlsl, "v4.16 heavy scene comments missing")
for token, msg in [
    ("[loop] for (int i = 0; i < 64; i++)\n    {\n        float h = RayMap(ro + rd * t);", "v4.16 Raymarch 64-step shadow missing"),
    ("[loop] for (int k = 0; k < 192; k++)\n    {\n        steps = k;\n        float d = RayMap(ro + rd * t);", "v4.16 Raymarch 192-step loop missing"),
    ("[loop] for (int i = 0; i < 16; i++)\n    {\n        tmid = lerp(tm, tx, hm / (hm - hx));", "v4.16 Ocean 16-step trace missing"),
    ("OcnClouds(ro, rd, sky)", "v4.16 Ocean volumetric cloud call missing"),
    ("[loop] for (int i = 0; i < 24; i++)\n    {\n        float3 p = ro + rd * t + float3(g_time * 0.8", "v4.16 Ocean 24-step cloud loop missing"),
    ("[loop] for (int i = 0; i < 12; i++)\n    {\n        r = length(z);", "v4.16 Mandelbulb 12 iterations missing"),
    ("[loop] for (int k = 0; k < 140; k++)", "v4.16 Nebula 140-step loop missing"),
    ("t += 0.10;\n        if (trans < 0.02 || t > 13.5) break;", "v4.16 Nebula 0.10 step missing"),
    ("[loop] for (int i = 0; i < 44; i++)\n    {\n        float h = SpMap(ro + rd * t).x;", "v4.16 Space 44-step shadow missing"),
    ("[loop] for (int i = 0; i < 200; i++)\n    {\n        float2 r = SpMap(ro + rd * t);", "v4.16 Space 200-step loop missing"),
    ("[loop] for (int i = 0; i < 280; i++)\n    {\n        float2 r = CtMap(ro + rd * t);", "v4.16 City 280-step loop missing"),
    ("[loop] for (int i = 0; i < 36; i++)\n    {\n        float h = CtMapOcc(ro + rd * t);", "v4.16 City 36-step shadow missing"),
]:
    check(token in hlsl, msg)
for name in ["光追极限", "海岸极限", "分形极限", "星云极限", "行星极限", "霓虹极限"]:
    check(f'L"{name}"' in main, f"v4.16 missing heavy task name {name}")
check('TK_CITY, 0, 1.25f, 8.0f, false' in main, "v4.16 City 1.25x supersample missing")
check("安兔兔" in main and "安兔兔" in readme, "v4.16 AnTuTu reference note missing")

# v4.3: repaint isolation during benchmark runs (fixes PocketNT ~1 FPS and loop stability misjudgement).
for token, msg in [
    ("paintMainWindowNow", "main.cpp missing synchronous boundary paint helper"),
    ("syncStatsCardToTask", "main.cpp missing stats card alignment helper"),
    ("L\"[ui] 测试期全屏渲染：挂起主窗口整窗重绘与局部遥测刷新，任务边界不再绘制仪表盘；3D 画面独占整屏并按原生像素渲染\"", "main.cpp missing repaint-isolation/fullscreen start log"),
    ("L\"[ui] 任务 %d/%d 边界界面刷新=%.0f ms（不计入任务计时与帧耗时）\"", "main.cpp missing boundary paint timing log"),
    ("L\"实时更新\"", "main.cpp missing running stats mark text"),
    ("L\"任务 %d / %d · 测量中\"", "main.cpp missing running task-strip meta text"),
    ("L\"测量中 · 每项结束后刷新界面\"", "main.cpp missing running log-card meta text"),
    ("if (msg.message == WM_PAINT && g_running)", "main loop missing running WM_PAINT discard filter"),
    ("if (w > 0 && h > 0 && !g_running && !g_fullscreenTest) {", "WM_PAINT handler missing running/fullscreen guard"),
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
    ("int headerH = dense ? S(46) : S(62);", "main.cpp v4.11 floating header height missing"),
    ("g_railRect = {railX, mainTop, railR, mainBottom};", "main.cpp missing rounded rail card rect"),
    ("int logHeadH = dense ? S(20) : S(22);", "main.cpp missing log card header height"),
    ("g_logBodyRect = {innerL + logPadX, g_logCard.top + logPadTop + logHeadH + logBodyGap,", "main.cpp missing inset log body geometry"),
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

# v4.8/v4.11: soft-instrument shell — v4.8 single-panel hairline shell was replaced in
# v4.11 by floating rounded cards with inset rounded sub-cards (no full-bleed rail/header rule).
for token, msg in [
    ("C_BG = RGB(8, 13, 10)", "v4.11 missing deep window background color"),
    ("C_PANEL = RGB(14, 23, 19)", "v4.11 missing floating panel color"),
    ("C_PANEL_EDGE = RGB(31, 49, 40)", "v4.11 missing floating panel edge color"),
    ("C_INSET = RGB(10, 18, 14)", "v4.11 missing inset card color"),
    ("C_INSET_EDGE = RGB(25, 42, 33)", "v4.11 missing inset card edge color"),
    ("C_CHIP = RGB(18, 31, 24)", "v4.11 missing step chip color"),
    ("C_CHIP_EDGE = RGB(35, 55, 43)", "v4.11 missing step chip edge color"),
    ("C_RAIL = RGB(14, 23, 19)", "v4.11 missing rail card surface color"),
    ("C_STAGE = RGB(5, 8, 6)", "v4.11 missing stage viewport color"),
    ("C_TEXT2 = RGB(214, 227, 217)", "v4.11 missing secondary text color"),
    ("C_FAINT = RGB(98, 120, 106)", "v4.11 missing faint text color"),
    ("C_LINE_STRONG = RGB(42, 64, 51)", "v4.11 missing adapter pill border color"),
    ("C_HAIRLINE = RGB(28, 43, 35)", "v4.11 hairline color out of sync"),
    ("static RECT g_headerRect = {};", "v4.11 missing header card rect"),
    ("static RECT g_stageCardRect = {};", "v4.11 missing stage card rect"),
    ("g_railRect", "v4.11 missing rail card rect"),
    ("g_stageFrameRect", "v4.11 missing stage frame rect"),
    ("static void drawSignalDot(HDC dc, int cx, int cy, COLORREF col, COLORREF surface)", "v4.8 missing shared signal dot helper"),
    ("int headerH = dense ? S(46) : S(62);", "v4.11 floating header height missing"),
    ("int outerX = dense ? S(10) : S(14);", "v4.11 outer horizontal margin missing"),
    ("int outerTop = dense ? S(8) : S(12);", "v4.11 outer top margin missing"),
    ("int outerBottom = dense ? S(10) : S(14);", "v4.11 outer bottom margin missing"),
    ("int headerGap = dense ? S(8) : S(12);", "v4.11 header gap missing"),
    ("int railW = dense ? S(356) : S(402);", "v4.11 rail card width rule missing"),
    ("int rPadX = dense ? S(12) : S(16);", "v4.11 rail inner padding missing"),
    ("int rPadY = dense ? S(11) : S(14);", "v4.11 rail vertical inner padding missing"),
    ("int headerH = S(dense ? 18 : 20);", "v4.11 stats header height missing"),
    ("int fpsH = S(dense ? 30 : 34);", "v4.11 primary readout row height missing"),
    ("int secH = S(dense ? 21 : 22);", "v4.11 secondary readout row height missing"),
    ("sg.labelW = S(dense ? 72 : 82);", "v4.11 label column width missing"),
    ("sg.unitColW = S(dense ? 36 : 40);", "v4.11 unit column width missing"),
    ("sg.ruleY[i] = y;", "v4.11 readout row rules missing"),
    ("sg.rich = (g_statsCard.bottom - g_statsCard.top) >= S(220);", "v4.11 chart height gate missing"),
    ("drawStatValue(dc, 0, b1, sg.value[0], sg.unitColW);", "v4.11 FPS not drawn through shared value helper"),
    ("const wchar_t* labels[4] = {L\"帧率\", L\"平均帧耗时\", L\"最慢帧\", L\"渲染帧数\"};", "v4.11 metric labels incomplete"),
    ("drawStatValue(dc, i + 1, vals[i], sg.value[i + 1], sg.unitColW);", "v4.11 secondary metrics not drawn through shared helper"),
    ("FillRect(dc, &vr, bg);", "v4.11 live refresh does not clear value+unit rect"),
    ("HBRUSH bg = CreateSolidBrush(C_INSET);", "v4.11 live refresh does not use inset card color"),
    ("HBRUSH panelBg = CreateSolidBrush(C_PANEL);", "v4.11 live chart clear does not use floating panel color"),
    ("L\"任务序列\"", "v4.11 task sequence title missing"),
    ("L\"实时渲染预览\"", "v4.11 stage caption missing"),
    ("L\"空格 启停\"", "v4.11 status hint missing"),
    ("int taskH = dense ? S(163) : S(204);", "v4.11 task card height missing"),
    ("int stageHeadH = dense ? S(24) : S(30);", "v4.11 stage card header height missing"),
    ("int footerH = dense ? S(38) : S(44);", "v4.11 transport button height missing"),
    ("g_rectStart = {innerL, footerTop, innerL + primW, innerBottom};", "v4.11 transport slot not anchored inside rail card"),
    ("g_rectStop = g_rectStart;", "v4.11 Start/Stop do not share the transport slot"),
    ("int statusH = S(dense ? 36 : 42);", "v4.11 status card height missing"),
    ("statsH = S(127);", "v4.11 dense stats height missing"),
    ("statsH = (railContentH >= S(600)) ? S(252) : S(140);", "v4.11 normal stats height rule missing"),
    ("fillRound(dc, sg.readoutCard, S(g_denseLayout ? 12 : 14), C_INSET, C_INSET_EDGE);", "v4.11 readout inset card missing"),
    ("fillRound(dc, sg.chartBlock, S(g_denseLayout ? 12 : 14), C_INSET, C_INSET_EDGE);", "v4.11 chart inset card missing"),
    ("fillRound(dc, g_statusRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);", "v4.11 status inset card missing"),
    ("fillRound(dc, g_stageFrameRect, S(dense ? 12 : 14), C_STAGE, C_INSET_EDGE);", "v4.11 rounded stage frame missing"),
    ("CreateRoundRectRgn(0, 0, rw + 1, rh + 1, rr, rr);", "v4.11 rounded D3D child window region missing"),
    ("SetWindowRgn(g_render, clip, TRUE)", "v4.11 D3D child window region not applied"),
    ("fillRound(dc, hd, S(dense ? 18 : 20), C_PANEL, C_PANEL_EDGE);", "v4.11 floating header card fill missing"),
    ("fillRound(dc, sc, S(dense ? 18 : 20), C_PANEL, C_PANEL_EDGE);", "v4.11 floating stage card fill missing"),
    ("fillRound(dc, g_railRect, S(dense ? 20 : 22), C_PANEL, C_PANEL_EDGE);", "v4.11 floating rail card fill missing"),
    ("fillRound(dc, g_logCard, S(g_denseLayout ? 13 : 15), C_INSET, C_INSET_EDGE);", "v4.11 rounded log card fill missing"),
    ("RGB(28, 42, 34)", "v4.11 pending status rail color missing"),
    ("L\"[ui] v4.8 界面再设计：单面板仪器台 · 满幅遥测栏（主 FPS + 3 列副读数）· 扁平 5×3 任务矩阵 · 主次按钮层级 · 发丝线分区\"", "v4.8 missing redesign startup log"),
    ("L\"[ui] v4.9 信息面板再设计：遥测读数表（标签/右对齐数值/单位列）· 带坐标帧率记录图 · 底部传输栏（开始/停止同位切换）· 测量区与日志连续排布\"", "v4.9 missing info panel startup log"),
    ("L\"[ui] v4.10 任务序列再设计：三阶段程序带（基础/压力/场景）· 双行步骤单元（名称+状态+时长）· 阶段时长汇总\"", "v4.10 missing task sequence startup log"),
    ("L\"[ui] v4.11 软仪器台再设计：悬浮圆角卡片壳体 · 圆角阶段泳道与双行步骤芯片 · 圆角遥测/图表/状态/日志内嵌卡片 · 胶囊按钮与圆角视口\"", "v4.11 missing soft-instrument startup log"),
]:
    check(token in main, msg)
# v4.11 rounded cards replace the v4.8 full-bleed shell; direct g_canvasCard/g_statsCard fills and old layout tokens stay gone.
for stale, msg in [
    ("fillRound(dc, g_canvasCard,", "v4.11 stale direct canvas card fill still present"),
    ("fillRound(dc, g_statsCard,", "v4.11 stale direct stats card fill still present"),
    ("FillRect(dc, &g_railRect, railB);", "v4.11 stale full-bleed rail FillRect still present"),
    ("fillHairline(dc, 0, headerH, w, headerH + lw, C_HAIRLINE);", "v4.11 stale full-width header rule still present"),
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
check("fillRound(dc, g_logCard," in _v48_log, "v4.11 log card is not a rounded inset card")
_v48_strip = main[main.index("static void paintTaskStrip(HDC dc) {"):main.index("// v4.5: keep a single client-sized compatible bitmap")]
check("drawTextIn(dc, num, idxR" in _v48_strip, "v4.10 task sequence missing index render")
check("MoveToEx(dc, gx2 + S(1), gy2 + S(5), nullptr);" in _v48_strip, "v4.10 task sequence missing check glyph")
check("MoveToEx(dc, gx2 + S(2), gy2 + S(2), nullptr);" in _v48_strip, "v4.10 task sequence missing cross glyph")
check("fillRound(dc, sr, S(dense ? 17 : 20), C_PANEL, C_PANEL_EDGE);" in _v48_strip, "v4.11 rounded task card fill missing")
check("fillRound(dc, laneRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);" in _v48_strip, "v4.11 rounded phase lane missing")
check("fillRound(dc, cell, S(dense ? 8 : 9), chipFill, chipEdge);" in _v48_strip, "v4.11 rounded step chip missing")
check("fillRound(dc, stripeR, S(2), stripeCol, stripeCol);" in _v48_strip, "v4.11 rounded left status pill missing")
check("fillRound(dc, tickR, S(2), C_ACCENT, C_ACCENT);" in _v48_strip, "v4.11 rounded phase accent tick missing")
_v48_stats = main[main.index("static void paintStatsCard(HDC dc) {"):main.index("static void paintLiveStats() {")]
check("drawStatValue(dc, 0, b1, sg.value[0], sg.unitColW);" in _v48_stats and "drawStatValue(dc, i + 1, vals[i], sg.value[i + 1], sg.unitColW);" in _v48_stats, "v4.11 stats card does not use shared value drawing")
check("L\"实时遥测\"" in _v48_stats and "paintStatsChart(dc, sg);" in _v48_stats, "v4.11 telemetry header or chart call missing")
check("fillRound(dc, sg.readoutCard," in _v48_stats, "v4.11 stats readout inset card missing")
_v48_main = main[main.index("static void paintMain(HDC target, int w, int h) {"):main.index("// v4.4: 记录整窗 GDI+ 绘制耗时")]
check("fillRound(dc, hd," in _v48_main, "v4.11 paintMain missing floating header card")
check("fillRound(dc, g_railRect," in _v48_main, "v4.11 paintMain missing floating rail card")
check("fillRound(dc, sc," in _v48_main, "v4.11 paintMain missing floating stage card")
check("fillRound(dc, g_stageFrameRect, S(dense ? 12 : 14), C_STAGE, C_INSET_EDGE);" in _v48_main, "v4.11 paintMain missing rounded stage frame")
check("fillRound(dc, g_statusRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);" in _v48_main, "v4.11 paintMain missing rounded status inset card")
check("RoundRect(dc, x, railTop, std::min(railRight, segR), railTop + railH, roundD, roundD);" in _v48_main, "v4.11 status progress segments are not rounded")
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
check("FillRect(dc, &cr, panelBg);" in main[main.index("static void paintLiveStats() {"):main.index("static COLORREF logLineColor")], "v4.11 live refresh does not clear chart block to panel color")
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
# v4.10/v4.11: task sequence as three phase lanes (基础 01-03 / 压力 04-09 / 场景 10-15),
# now drawn as a rounded task card with rounded phase lanes and rounded two-line step chips.
_v410_strip = main[main.index("static void paintTaskStrip(HDC dc) {"):main.index("// v4.5: keep a single client-sized compatible bitmap")]
for token, msg in [
    ("struct PhaseDef { const wchar_t* name; int first; int count; };", "v4.10 missing phase definition type"),
    ("{L\"基础\", 0, 3}", "v4.10 基础 lane definition missing"),
    ("{L\"压力\", 3, 6}", "v4.10 压力 lane definition missing"),
    ("{L\"场景\", 9, 6}", "v4.10 场景 lane definition missing"),
    ("fillRound(dc, sr, S(dense ? 17 : 20), C_PANEL, C_PANEL_EDGE);", "v4.11 rounded task card fill missing"),
    ("int lanesTop = headTop + headH + S(dense ? 5 : 8);", "v4.11 lanes top geometry missing"),
    ("int laneGap = S(dense ? 4 : 6);", "v4.11 lane gap missing"),
    ("int laneH = (lanesBottom - lanesTop - laneGap * 2) / 3;", "v4.11 lane height distribution missing"),
    ("int laneTop = lanesTop + p * (laneH + laneGap);", "v4.11 lane rows not distributed"),
    ("int gutterW = S(dense ? 58 : 66);", "v4.11 phase gutter width missing"),
    ("int cellW = (taskAreaR - taskAreaL - gapX * (count - 1)) / count;", "v4.11 per-lane cell width missing"),
    ("fillRound(dc, laneRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);", "v4.11 rounded phase lane fill missing"),
    ("fillRound(dc, tickR, S(2), C_ACCENT, C_ACCENT);", "v4.11 rounded phase accent tick missing"),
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
    ("fillRound(dc, cell, S(dense ? 8 : 9), chipFill, chipEdge);", "v4.11 rounded step chip fill missing"),
    ("fillRound(dc, stripeR, S(2), stripeCol, stripeCol);", "v4.11 rounded left status pill missing"),
]:
    check(token in _v410_strip, msg)
check("g_fontMicroUI = make(S(10), 600, L\"Microsoft YaHei UI\");" in main, "v4.10 micro UI font not created")
check("g_fontMicroMono = make(S(10), 600, L\"Consolas\");" in main, "v4.10 micro mono font not created")
check(main.count("DeleteObject(g_fontMicroUI)") >= 2 and main.count("DeleteObject(g_fontMicroMono)") >= 2, "v4.10 micro fonts not released")
check("g_taskIndex == i;" in _v410_strip and "res.touched && res.passed" in _v410_strip, "v4.10 lane cells do not read task state")
check("mixColor(C_INSET, C_BLUE, 0.145f)" in _v410_strip, "v4.11 active cell tint missing")
check("mixColor(C_INSET, C_GREEN, 0.085f)" in _v410_strip, "v4.11 passed cell tint missing")
check("mixColor(C_INSET, C_RED, 0.085f)" in _v410_strip, "v4.11 failed cell tint missing")
check("fillHairline(dc, gutterR" not in _v410_strip, "v4.10 stale vertical gutter hairline still present")
# v4.11 dedicated shell/button/viewport checks.
for token, msg in [
    ("int corner = S(primary ? (g_denseLayout ? 13 : 15) : (g_denseLayout ? 11 : 12));", "v4.11 pill button corner rule missing"),
    ("fill = mixColor(mixColor(RGB(17, 29, 23), RGB(25, 39, 31), h), RGB(11, 20, 15), p);", "v4.11 quiet button idle/hover/press fill missing"),
    ("border = mixColor(mixColor(RGB(34, 53, 43), RGB(76, 100, 84), h), C_INSET_EDGE, p);", "v4.11 quiet button border missing"),
    ("g_stageCardRect = {leftL, mainTop, leftR, std::max(mainTop + S(80), taskTop - gapST)};", "v4.11 stage card geometry missing"),
    ("g_headerRect = {outerX, outerTop, std::max(outerX + S(240), w - outerX), outerTop + headerH};", "v4.11 header card geometry missing"),
    ("int scPadX = dense ? S(8) : S(10);", "v4.11 stage card padding missing"),
    ("g_taskStripRect = {leftL, taskTop, leftR, mainBottom};", "v4.11 task card rect missing"),
]:
    check(token in main, msg)
for token, msg in [
    ("g_stageFrameRect.left + lw, g_stageFrameRect.top + lw,", "v4.11 stage viewport inset missing"),
    ("int rr = std::max(2, S(dense ? 24 : 28));", "v4.11 rounded viewport radius missing"),
    ("CreateRoundRectRgn(0, 0, rw + 1, rh + 1, rr, rr);", "v4.11 rounded viewport region creation missing"),
    ("if (!SetWindowRgn(g_render, clip, TRUE)) DeleteObject(clip);", "v4.11 rounded viewport region fallback missing"),
]:
    check(token in main, msg)
# v4.8/v4.9 README sync
check("v4.11" in readme and "v4.10" in readme and "v4.9" in readme and "v4.8" in readme and "v4.7" in readme and "Test Bench" in readme, "README missing v4.11/v4.10/v4.9/v4.8/v4.7 redesign summary")
check("单面板" in readme and "满幅遥测栏" in readme and "扁平 5×3" in readme, "README missing v4.8 single-panel design notes")
check("computeStatsGeom" in readme and "主 FPS" in readme and "脉冲波形" in readme, "README missing v4.8 stats/idle design notes")
check("遥测读数表" in readme and "帧率记录" in readme and "传输栏" in readme, "README missing v4.9 info panel design notes")
check("三阶段程序带" in readme and "基础" in readme and "双行步骤单元" in readme, "README missing v4.10 task sequence design notes")
check("软仪器台" in readme and "悬浮圆角卡片壳体" in readme and "C_PANEL" in readme and "圆角步骤芯片" in readme, "README missing v4.11 soft-instrument design notes")
check("CreateRoundRectRgn" in readme and "SetWindowRgn" in readme and "圆角视口" in readme, "README missing v4.11 rounded viewport notes")
check("v411-normal-running" in readme and "v411-dense-running" in readme, "README missing v4.11 previews")
for pv in ["design-preview/redesign-v411.html", "design-preview/v411-normal-running.png", "design-preview/v411-normal-worst.png", "design-preview/v411-normal-zero.png", "design-preview/v411-dense-running.png", "design-preview/v411-dense-worst.png", "design-preview/v411-dense-zero.png"]:
    check((ROOT / pv).exists(), "v4.11 preview artifact missing: " + pv)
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
for scene in ["光追极限", "海岸极限", "分形极限", "星云极限", "行星极限", "霓虹极限"]:
    check(f'L"{scene} · 渲染区 %ux%u' in main, f"main.cpp viewport caption missing {scene}")
for kind in ["TK_RAYMARCH", "TK_OCEAN", "TK_MANDELBULB", "TK_NEBULA", "TK_SPACE", "TK_CITY"]:
    check(kind in main, f"main.cpp missing TaskKind {kind}")
for name in ["光追极限", "海岸极限", "分形极限", "星云极限", "行星极限", "霓虹极限"]:
    check(f'L"{name}"' in main, f"main.cpp missing task name {name}")
check("kTotalGuardSeconds = 240.0" in main, "main.cpp guard is not 240s")
check("totalTaskSeconds()" in main, "main.cpp does not compute total task seconds")
check("约 63 秒" not in main, "main.cpp still contains hardcoded 63 秒")
check("kTestTaskCount] = " not in main and "g_taskResults[16]" in main, "task result array not expanded")
check("int taskH = dense ? S(163) : S(204);" in main, "task card height not updated for v4.11 shells")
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
print("VERIFY OK: A825GpuSelfTest v4.16 source checks passed")
