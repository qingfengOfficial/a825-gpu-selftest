#!/usr/bin/env python3
"""Static acceptance checks for A825GpuSelfTest v4.0 (self-developed GUI + 6 ported scenes)."""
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
check("A825 GPU 渲染自测 v4.0" in main, "main.cpp missing v4.0 window title/log")
for kind in ["TK_RAYMARCH", "TK_OCEAN", "TK_MANDELBULB", "TK_NEBULA", "TK_SPACE", "TK_CITY"]:
    check(kind in main, f"main.cpp missing TaskKind {kind}")
for name in ["光线步进", "海洋渲染", "分形灯泡", "深空星云", "太空行星", "霓虹城市"]:
    check(f'L"{name}"' in main, f"main.cpp missing task name {name}")
check("kTotalGuardSeconds = 240.0" in main, "main.cpp guard is not 240s")
check("totalTaskSeconds()" in main, "main.cpp does not compute total task seconds")
check("约 63 秒" not in main, "main.cpp still contains hardcoded 63 秒")
check("kTestTaskCount] = " not in main and "g_taskResults[16]" in main, "task result array not expanded")
check("int rows = (kTestTaskCount + cols - 1) / cols;" in main, "task strip rows not dynamic")
check("int taskStripH = S(138);" in main, "task strip height not updated for 3 rows")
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
check("v4.0" in readme and "15 项" in readme and "111" in readme, "README v4.0 summary incomplete")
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
print("VERIFY OK: A825GpuSelfTest v4.0 source checks passed")
