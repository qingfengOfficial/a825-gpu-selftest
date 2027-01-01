#!/usr/bin/env python3
"""Static acceptance checks for A825GpuSelfTest v4.3 (self-developed GUI + 6 ported scenes + UI polish + dense layout + repaint isolation)."""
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
check("A825 GPU 渲染自测 v4.3" in main, "main.cpp missing v4.3 window title")
check("开始 GPU 压力测试与驱动适配性体检 (v4.3)" in main, "main.cpp missing v4.3 start log")
rc = text("app.rc")
check('"FileVersion", "4.3.0.0"' in rc and '"ProductVersion", "4.3.0.0"' in rc, "app.rc FileVersion/ProductVersion is not 4.3.0.0")
check("FILEVERSION 4,3,0,0" in rc and "PRODUCTVERSION 4,3,0,0" in rc, "app.rc fixed FILEVERSION is not 4,3,0,0")

# v4.3: repaint isolation during benchmark runs (fixes PocketNT ~1 FPS and loop stability misjudgement).
for token, msg in [
    ("paintMainWindowNow", "main.cpp missing synchronous boundary paint helper"),
    ("syncStatsCardToTask", "main.cpp missing stats card alignment helper"),
    ("L\"[ui] 测量期间挂起主窗口重绘与周期刷新，仅在任务边界同步绘制一次，避免 GDI+ 重绘阻塞渲染帧\"", "main.cpp missing repaint-isolation start log"),
    ("L\"[ui] 任务 %d/%d 边界界面刷新=%.0f ms（不计入任务计时与帧耗时）\"", "main.cpp missing boundary paint timing log"),
    ("L\"测量中 · 结束刷新\"", "main.cpp missing running stats mark text"),
    ("L\"任务 %d / %d · 测量中\"", "main.cpp missing running task-strip meta text"),
    ("L\"测量中 · 每项结束后刷新界面\"", "main.cpp missing running log-card meta text"),
    ("if (msg.message == WM_PAINT && g_running)", "main loop missing running WM_PAINT discard filter"),
    ("if (w > 0 && h > 0 && !g_running) paintMain(dc, w, h);", "WM_PAINT handler missing running guard"),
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
    ("int contentTop = dense ? S(60) :", "main.cpp dense header height missing"),
    ("int maxStats = contentH - stagger - S(70);", "main.cpp missing guaranteed log card reserve"),
    ("int logHead = dense ? S(33) : S(45);", "main.cpp missing dense log header"),
    ("g_testAborted", "main.cpp missing explicit abort flag"),
    ("L\"未通过 · 通过 %d / %d\"", "main.cpp missing failed task-strip meta text"),
    ("mark = L\"未通过\"; markColor = C_RED;", "main.cpp missing failed stats mark"),
    ("MoveToEx(dc, ix + S(4), iy + S(4), nullptr);", "main.cpp missing failed chip cross icon"),
    ("iconFg = RGB(255, 150, 140);", "main.cpp missing red failed chip icon color"),
]:
    check(token in main, msg)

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
check("int taskStripH = dense ? S(124) : S(138);" in main, "task strip height not updated for 3 rows")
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
check("v4.3" in readme and "v4.2" in readme and "v4.1" in readme and "v4.0" in readme and "15 项" in readme and "111" in readme, "README v4.3 summary incomplete")
check("测量期挂起主窗口重绘" in readme or "运行期挂起主窗口重绘" in readme or "测量期间挂起主窗口重绘" in readme, "README missing repaint isolation note")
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
print("VERIFY OK: A825GpuSelfTest v4.3 source checks passed")
