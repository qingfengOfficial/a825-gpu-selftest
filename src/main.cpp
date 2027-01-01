#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif

#include <windows.h>
#include <d3d11.h>
#include <d3d11_1.h>
#include <dxgi.h>
#include <shellapi.h>
#include <gdiplus.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <string>
#include <utility>
#include <vector>

#include "resource.h"
#include "shaders_vs.h"
#include "shaders_ps.h"
#include "shaders_ps_copy.h"
#include "shaders_ps_fur.h"
#include "shaders_ps_pattern.h"
#include "shaders_vs3d.h"
#include "shaders_ps3d.h"
#include "shaders_cs_probe.h"
#include "shaders_ps_raymarch.h"
#include "shaders_ps_ocean.h"
#include "shaders_ps_mandelbulb.h"
#include "shaders_ps_nebula.h"
#include "shaders_ps_space.h"
#include "shaders_ps_city.h"

#ifndef PROCESSOR_ARCHITECTURE_ARM64
#define PROCESSOR_ARCHITECTURE_ARM64 12
#endif

static const wchar_t* kMainClass = L"A825GpuSelfTestMain";
static const wchar_t* kRenderClass = L"A825RenderChild";

// ---------------- Theme (v4.8 "Test Bench": single-panel instrument, graphite + signal orange) ----------------
// v4.8 removes the floating-card dashboard and commits to one full-bleed instrument chassis:
// graphite stage on the left, a darker telemetry rail on the right, separators instead of
// stacked cards. Colour does work: orange is the single primary action / brand signal, blue
// is live measurement, green/red/amber are pass/fail/warn only. Surfaces use one hairline
// elevation; only the stage viewport and controls are rounded.
static const COLORREF C_BG = RGB(8, 13, 10);
static const COLORREF C_PANEL = RGB(14, 23, 19);
static const COLORREF C_PANEL_EDGE = RGB(31, 49, 40);
static const COLORREF C_INSET = RGB(10, 18, 14);
static const COLORREF C_INSET_EDGE = RGB(25, 42, 33);
static const COLORREF C_CHIP = RGB(18, 31, 24);
static const COLORREF C_CHIP_EDGE = RGB(35, 55, 43);
static const COLORREF C_CARD = RGB(14, 23, 19);
static const COLORREF C_CARD_BORDER = RGB(25, 42, 33);
static const COLORREF C_RAIL = RGB(14, 23, 19);
static const COLORREF C_STAGE = RGB(5, 8, 6);
static const COLORREF C_LINE_STRONG = RGB(42, 64, 51);
static const COLORREF C_MATRIX_LINE = RGB(28, 43, 35);
static const COLORREF C_TILE = RGB(18, 31, 24);
static const COLORREF C_TILE_BORDER = RGB(35, 55, 43);
static const COLORREF C_TEXT = RGB(238, 244, 238);
static const COLORREF C_TEXT2 = RGB(214, 227, 217);
static const COLORREF C_MUTED = RGB(159, 178, 165);
static const COLORREF C_DIM = RGB(127, 148, 134);
static const COLORREF C_FAINT = RGB(98, 120, 106);
static const COLORREF C_ACCENT = RGB(255, 138, 61);
static const COLORREF C_ACCENT_HOT = RGB(255, 162, 98);
static const COLORREF C_ACCENT_PRESS = RGB(224, 108, 38);
static const COLORREF C_ACCENT_INK = RGB(16, 21, 16);
static const COLORREF C_GREEN = RGB(94, 214, 143);
static const COLORREF C_RED = RGB(255, 107, 94);
static const COLORREF C_AMBER = RGB(241, 184, 75);
static const COLORREF C_BLUE = RGB(112, 199, 255);
static const COLORREF C_LOG_NORMAL = RGB(185, 202, 190);
static const COLORREF C_LOG_ERROR = RGB(255, 131, 119);
static const COLORREF C_LOG_STAT = RGB(124, 199, 255);
static const COLORREF C_LOG_STAGE = RGB(214, 182, 246);
static const COLORREF C_LOG_OK = RGB(126, 224, 165);
static const COLORREF C_LOG_WARN = RGB(241, 184, 75);
static const COLORREF C_HAIRLINE = RGB(28, 43, 35);

static ULONG_PTR g_gdiplusToken = 0;

enum ButtonId : int {
    BTN_NONE = 0,
    BTN_START = 1,
    BTN_STOP = 2,
    BTN_COPY = 3,
    BTN_OPEN = 4
};

// v4.0: self-developed Win32 GUI suite integrating six third-party 3D pixel-shader
// scenes ported from AIO-Graphics-Test (Apache-2.0) alongside the v3.x market-style suite.
enum TaskKind : int {
    TK_CAPS = 0,      // driver compatibility query: adapter/caps/formats/MSAA/compute/pipeline probes
    TK_CLEAR,         // clear + Present smoke check
    TK_SCENE3D,       // real 3D mesh rendering: instanced torus, depth buffer, lighting
    TK_FUR,           // FurMark-style ray-marched furry torus burn-in
    TK_LOOPS,         // 3DMark-style repeated 3D scene loops + frame-rate stability score
    TK_ADAPTIVE,      // OCCT-style variable load / transient switching
    TK_VRAM,          // VRAM write + read-back + pixel-accurate verification
    TK_SCALING,       // offscreen scale switching (50% <-> 100%)
    TK_SUSTAINED,     // sustained heavy fur load
    TK_RAYMARCH,      // v4.0 port: SDF raymarch scene (AIO-Graphics-Test)
    TK_OCEAN,         // v4.0 port: ocean heightfield scene
    TK_MANDELBULB,    // v4.0 port: power-8 fractal raymarch
    TK_NEBULA,        // v4.0 port: volumetric emission/absorption nebula
    TK_SPACE,         // v4.0 port: procedural planet + chrome reflections
    TK_CITY           // v4.0 port: night city avenue + wet-road reflections
};

struct TestTaskDef {
    const wchar_t* name;
    const wchar_t* desc;
    TaskKind kind;
    int iterations;
    float renderScale;
    float duration;
    bool alternateScale;
};

static const TestTaskDef kTestTasks[] = {
    {L"驱动体检", L"D3D11 设备/驱动/格式/MSAA/Compute/UAV 能力查询与兼容性判定", TK_CAPS,     0,  1.0f, 2.0f,  false},
    {L"呈现检查", L"清屏 + Present(0,0) 冒烟检查",                         TK_CLEAR,    1,  0.5f, 2.0f,  false},
    {L"3D场景",   L"真 3D：64 实例化环面网格 / 顶点+索引+实例缓冲 / D24S8 深度缓冲 / 动态光照", TK_SCENE3D, 0, 1.0f, 12.0f, false},
    {L"循环稳定", L"3DMark 式 3D 场景 4 轮循环，帧率稳定性 ≥97% 通过",      TK_LOOPS,    0,  1.0f, 12.0f, false},
    {L"自适变载", L"OCCT 式 3D 实例数变载 16→32→48→64→6→64→6→64（每秒切换）", TK_ADAPTIVE, 64, 1.0f, 8.0f,  false},
    {L"显存校验", L"VRAM 1024×1024 图案回读逐像素校验",                    TK_VRAM,     0,  1.0f, 4.0f,  false},
    {L"缩放切换", L"离屏渲染区 100% ↔ 50% 切换 + PSCopy 拉伸",            TK_SCALING,  12, 1.0f, 3.0f,  true},
    {L"甜甜圈",   L"FurMark 式光线步进毛绒圆环单次烤机",                   TK_FUR,      0,  1.0f, 10.0f, false},
    {L"持续烤机", L"FurMark 式持续高负载烤机",                             TK_SUSTAINED,0,  1.0f, 10.0f, false},
    {L"光追极限", L"重载场景（安兔兔式思路）：192 步 SDF 光线步进 + 64 步软阴影 + AO 极限压力", TK_RAYMARCH, 0, 1.0f, 8.0f, false},
    {L"海岸极限", L"重载场景（安兔兔式思路）：24 步体积云 + 16 次海面高度二分 + 8 层 FBM 法线/菲涅尔反射", TK_OCEAN, 0, 1.0f, 8.0f, false},
    {L"分形极限", L"重载场景（安兔兔式思路）：12 次幂 Mandelbulb 192 步光线步进 + 轨道陷阱着色", TK_MANDELBULB, 0, 1.0f, 8.0f, false},
    {L"星云极限", L"重载场景（安兔兔式思路）：140 步细采样体积发射/吸收星云 + 双频 FBM 尘埃带", TK_NEBULA, 0, 1.0f, 8.0f, false},
    {L"行星极限", L"重载场景（安兔兔式思路）：200 步行星/卫星光线步进 + 44 步软阴影 + 金属球反射", TK_SPACE, 0, 1.0f, 8.0f, false},
    {L"霓虹极限", L"重载场景（安兔兔式思路）：280 步 SDF 夜景城市 + 36 步阴影 + 湿路反射 + 1.25× 超采样", TK_CITY, 0, 1.25f, 8.0f, false},
};
static const int kTestTaskCount = (int)(sizeof(kTestTasks) / sizeof(kTestTasks[0]));

static int totalTaskSeconds() {
    int total = 0;
    for (int i = 0; i < kTestTaskCount; ++i) total += (int)(kTestTasks[i].duration + 0.5f);
    return total;
}

static const double kTotalGuardSeconds = 240.0;

struct TaskResultInfo {
    bool touched;
    bool completed;
    bool passed;
    int kind;
    double seconds;
    double avgFps;
    double avgMs;
    double maxMs;
    unsigned long long frames;
    double stability;
    double bestLoopFps;
    double worstLoopFps;
    int loopsDone;
    int vramPasses;
    int vramErrors;
    double adaptBestFps;
    double adaptWorstFps;
};

struct FrameCB {
    float time;
    float iterations;
    float resX;
    float resY;
};
// ---- v3.1 real 3D scene data ----
struct Mat4 { float m[16]; };

struct V3D {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
};

struct I3D {
    float m[16];
    float r, g, b, a;
};

struct Scene3DCB {
    float viewProj[16];
    float camPos[4];
    float lightDir[4];
    float params[4];
};

static const UINT k3dInstances = 64;
static const int k3dNu = 96;
static const int k3dNv = 48;


static HINSTANCE g_inst = nullptr;
static HWND g_main = nullptr;
static HWND g_render = nullptr;

static HFONT g_fontTitle = nullptr;
static HFONT g_fontSubtitle = nullptr;
static HFONT g_fontCardTitle = nullptr;
static HFONT g_fontStatLabel = nullptr;
static HFONT g_fontStatValue = nullptr;
static HFONT g_fontButton = nullptr;
static HFONT g_fontSmall = nullptr;
static HFONT g_fontMono = nullptr;
static HFONT g_fontIdleTitle = nullptr;
static HFONT g_fontMetric = nullptr;
static HFONT g_fontMetricSmall = nullptr;
static HFONT g_fontTaskName = nullptr;
static HFONT g_fontMicroUI = nullptr;    // v4.10: phase label / per-task state word (10 px)
static HFONT g_fontMicroMono = nullptr;  // v4.10: task index, duration, phase seconds (10 px mono)

static HCURSOR g_cursorHand = nullptr;
static float g_scale = 1.0f;

static RECT g_headerRect = {};       // v4.11 floating rounded header card
static RECT g_canvasCard = {};       // v4.11 left stage card bounds (header + rounded viewport)
static RECT g_stageCardRect = {};    // v4.11 rounded stage panel
static RECT g_renderRect = {};
static RECT g_stageFrameRect = {};   // 1px inset frame around the D3D child viewport
static RECT g_railRect = {};         // v4.11 rounded right telemetry rail card
static RECT g_taskStripRect = {};
static RECT g_taskJointToggleRect = {};  // v4.15: CPU+GPU 联合压力开关（任务序列卡标题右侧）
static RECT g_statsCard = {};
static RECT g_rectStart = {};
static RECT g_rectStop = {};
static RECT g_rectCopy = {};
static RECT g_rectOpen = {};
static RECT g_statusRect = {};
static RECT g_logCard = {};
static RECT g_logBodyRect = {};
// True on short logical work areas (e.g. PocketNT high-DPI tablets): compress header, stats,
// buttons and task strip so the log card always stays visible instead of collapsing.
static bool g_denseLayout = false;

static int g_hotButton = BTN_NONE;
static int g_pressedButton = BTN_NONE;
static int g_focusButton = BTN_NONE;
static bool g_showFocus = false;
static bool g_trackingMouse = false;
static int g_logScroll = 0;
static int g_logContentH = 0;
static int g_logViewH = 0;
static bool g_logFollow = true;
// v4.5: incremental log layout cache. Measuring every log line with DrawTextW(DT_CALCRECT)
// on each full-window repaint was O(total log) and reached 1.9 s at 250% DPI; now only newly
// appended lines are measured and the cache is invalidated on width/font/DPI/log-trim changes.
struct CachedLogLine {
    int y;
    int h;
    COLORREF color;
    std::wstring text;
};
static std::vector<CachedLogLine> g_logLayoutLines;
static size_t g_logLayoutConsumed = 0;
static int g_logLayoutTextW = -1;
static HFONT g_logLayoutFont = nullptr;
static float g_logLayoutScale = 0.0f;
static int g_logLayoutContentH = 0;
static std::wstring g_statusText = L"正在初始化…";
static std::wstring g_toastText;
static ULONGLONG g_toastStart = 0;
static ULONGLONG g_toastUntil = 0;
// v4.4: FeelCurve toast-exit defaults (enter 220 ms, hold 2600 ms, exit 190 ms, travel 16).
static const ULONGLONG kToastEnterMs = 220;
static const ULONGLONG kToastDwellMs = 2600;
static const int kToastExitMs = 190;
static const int kToastTravelPx = 16;

// v4.4: UI micro-interaction state ported from FeelCurve design references.
// All timer-driven motion is idle-only and benchmark-safe; slow full-window paints
// automatically fall back to static rendering so PocketNT stays responsive.
static bool g_animationsEnabled = true;
static bool g_slowUiPaint = false;
static bool g_slowPaintLogged = false;
static double g_lastUiPaintMs = 0.0;
static float g_btnHotAnim[5] = {0, 0, 0, 0, 0};
static float g_btnPressAnim[5] = {0, 0, 0, 0, 0};
static bool g_uiAnimTimerOn = false;
static ULONGLONG g_uiAnimLastTick = 0;

// click-ripple (FeelCurve): diameter 220 logical px, duration 320 ms; one ripple per button.
struct ButtonRipple {
    bool active;
    float x;
    float y;
    ULONGLONG startMs;
};
static ButtonRipple g_btnRipple[5] = {};
static const int kRippleSizePx = 220;
static const int kRippleMs = 320;

// copy-confirmation (FeelCurve): morph 280 ms, hold 1200 ms; icon morphs to a check and back.
static ULONGLONG g_copyOkStartMs = 0;
static bool g_copyStaticHold = false;
static const int kCopyMorphMs = 280;
static const int kCopyHoldMs = 1200;

// moving-border-button (FeelCurve): period 3 s, thickness 3, corner 12; phase pauses in background.
static const float kBorderPeriodSec = 3.0f;
static const int kBorderThicknessPx = 3;
static const int kBorderCornerPx = 10;
static float g_borderPhase = 0.0f;
static ULONGLONG g_borderLastMs = 0;
static bool g_borderRunning = false;
static void kickUiAnimation();
static void uiAnimTick();
static void settleUiAnimationsForRun();
static COLORREF mixColor(COLORREF a, COLORREF b, float t);

static double g_statFps = 0.0;
static double g_statAvgMs = 0.0;
static double g_statMaxMs = 0.0;
static uint64_t g_statFrames = 0;
static const int kFpsHistMax = 60;
static float g_fpsHist[kFpsHistMax] = {};
static int g_fpsHistCount = 0;

static bool g_initAttempted = false;

static ID3D11Device* g_device = nullptr;
static ID3D11DeviceContext* g_context = nullptr;
static IDXGISwapChain* g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static ID3D11Texture2D* g_offTex = nullptr;
static ID3D11RenderTargetView* g_offRtv = nullptr;
static ID3D11ShaderResourceView* g_offSrv = nullptr;
static ID3D11SamplerState* g_samp = nullptr;
static ID3D11VertexShader* g_vs = nullptr;
static ID3D11PixelShader* g_ps = nullptr;
static ID3D11PixelShader* g_psCopy = nullptr;
static ID3D11PixelShader* g_psFur = nullptr;
static ID3D11PixelShader* g_psPattern = nullptr;
static ID3D11PixelShader* g_psRaymarch = nullptr;
static ID3D11PixelShader* g_psOcean = nullptr;
static ID3D11PixelShader* g_psMandelbulb = nullptr;
static ID3D11PixelShader* g_psNebula = nullptr;
static ID3D11PixelShader* g_psSpace = nullptr;
static ID3D11PixelShader* g_psCity = nullptr;
// v4.16: fullscreen HUD (FPS / frame count / current task) drawn over the 3D test picture.
static ID3D11Texture2D* g_hudTex = nullptr;
static ID3D11ShaderResourceView* g_hudSrv = nullptr;
static ID3D11BlendState* g_hudBlend = nullptr;
static HDC g_hudDC = nullptr;
static HBITMAP g_hudBmp = nullptr;
static HGDIOBJ g_hudOldBmp = nullptr;
static void* g_hudBits = nullptr;
static HFONT g_hudFont = nullptr;
static int g_hudTexW = 0;
static int g_hudTexH = 0;
static int g_hudFontPx = 0;
static bool g_hudDirty = true;
static double g_hudFpsShown = 0.0;
static unsigned long long g_hudFramesShown = 0;
static int g_hudTaskShown = 0;
static bool g_hudJointShown = false;
static double g_hudCostMs = 0.0;
static ID3D11VertexShader* g_vs3d = nullptr;
static ID3D11PixelShader* g_ps3d = nullptr;
static ID3D11ComputeShader* g_csProbe = nullptr;
static int g_compatPass = 0;
static int g_compatWarn = 0;
static int g_compatFail = 0;
static ID3D11InputLayout* g_il3d = nullptr;
static ID3D11Buffer* g_vb3d = nullptr;
static ID3D11Buffer* g_ib3d = nullptr;
static ID3D11Buffer* g_inst3d = nullptr;
static ID3D11Buffer* g_cb3d = nullptr;
static ID3D11Texture2D* g_depth3dTex = nullptr;
static ID3D11DepthStencilView* g_dsv3d = nullptr;
static ID3D11RasterizerState* g_rs3d = nullptr;
static UINT g_indexCount3d = 0;
static bool g_3dReady = false;
static bool g_resGuardLogged = false;
static ID3D11Buffer* g_cb = nullptr;
static ID3D11Texture2D* g_vramTex = nullptr;
static ID3D11RenderTargetView* g_vramRtv = nullptr;
static ID3D11ShaderResourceView* g_vramSrv = nullptr;
static ID3D11Texture2D* g_vramStaging = nullptr;
static const UINT kVramSize = 1024;

static bool g_d3dOk = false;
static bool g_running = false;
// v4.13: 无边框全屏（整应用）与测试期全屏渲染（3D 画面独占整个客户区、原生分辨率无缩放上限）。
static bool g_windowFullscreen = false;
static bool g_fullscreenTest = false;

// v4.4: 空闲微动效总开关——运行期、系统减少动画或整窗绘制过慢（>75 ms 触发，<35 ms 恢复）时为静态。
static bool uiMotionAllowed() {
    return g_animationsEnabled && !g_running && !g_slowUiPaint;
}

static UINT g_backW = 0;
static UINT g_backH = 0;
static UINT g_renderW = 0;
static UINT g_renderH = 0;
static int g_iterations = 12;
static float g_taskScale = 1.0f;
static bool g_taskActive = false;
static int g_taskIndex = -1;
static double g_taskStartT = 0.0;
static double g_taskLastUiTick = 0.0;
static unsigned long long g_taskFrames = 0;
static double g_taskSumMs = 0.0;
static double g_taskMinMs = 1e9;
static double g_taskMaxMs = 0.0;
static bool g_taskClearOnly = false;
static bool g_taskAltScale = false;
static bool g_taskAltHigh = true;
static double g_taskLastSwitchT = 0.0;
static int g_taskSwitches = 0;
static bool g_fractalFirst = true;
static bool g_testCompleted = false;
static bool g_testAborted = false;
static int g_testPassed = 0;
static double g_testWallStart = 0.0;
static TaskResultInfo g_taskResults[16];
static int g_curKind = TK_CLEAR;
static int g_loopIndex = 0;
static int g_loopCount = 4;
static double g_loopStartT = 0.0;
static unsigned long long g_loopStartFrames = 0;
static double g_loopBest = 0.0;
static double g_loopWorst = 1e9;
static const int kAdaptLoadPct[8] = {25, 50, 75, 100, 10, 100, 10, 100};
static int g_adaptSegment = -1;
static int g_adaptInstances = (int)k3dInstances;
static double g_adaptSegStartT = 0.0;
static double g_adaptBestFps = 0.0;
static double g_adaptWorstFps = 1e9;
static unsigned long long g_adaptSegFrames = 0;
static double g_vramLastPassT = -1.0;
static int g_vramSeed = 0;
static int g_vramPasses = 0;
static int g_vramErrors = 0;
static bool g_vramReady = false;
static const UINT kMaxRenderW = 960;
static const UINT kMaxRenderH = 540;
static D3D_FEATURE_LEVEL g_featureLevel = (D3D_FEATURE_LEVEL)0;
static std::wstring g_adapterDesc = L"(未初始化)";
static std::wstring g_driverType = L"-";
static std::wstring g_exeDir;
static std::wstring g_logDir;
static std::wstring g_logPath;
static HANDLE g_logFile = INVALID_HANDLE_VALUE;
static std::wstring g_allLog;

// v4.5: reusable paint back buffer (sized to the client area, kept across repaints).
static HBITMAP g_paintBackBmp = nullptr;
static int g_paintBackW = 0;
static int g_paintBackH = 0;

static LARGE_INTEGER g_qpf = {};
static LARGE_INTEGER g_qpcStart = {};
static bool g_havePrev = false;
static double g_prevFrameTime = 0.0;
static double g_windowStart = 0.0;
static double g_testStart = 0.0;
static uint64_t g_frames = 0;
static uint64_t g_windowFrames = 0;
static double g_windowSumMs = 0.0;
static double g_windowMinMs = 1e9;
static double g_windowMaxMs = 0.0;
static uint64_t g_totalFrames = 0;
static double g_totalSumMs = 0.0;
static double g_totalMinMs = 1e9;
static double g_totalMaxMs = 0.0;

// ---------------- Small helpers ----------------
static int S(int v) {
    return (int)((float)v * g_scale + 0.5f);
}

static double nowSec() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)(c.QuadPart - g_qpcStart.QuadPart) / (double)g_qpf.QuadPart;
}

static std::wstring formatHr(HRESULT hr) {
    wchar_t buf[48];
    swprintf_s(buf, L"0x%08X", (unsigned)hr);
    std::wstring s = buf;
    if (hr == DXGI_ERROR_DEVICE_REMOVED) s += L" (DXGI_ERROR_DEVICE_REMOVED)";
    else if (hr == DXGI_ERROR_DEVICE_RESET) s += L" (DXGI_ERROR_DEVICE_RESET)";
    else if (hr == DXGI_ERROR_DEVICE_HUNG) s += L" (DXGI_ERROR_DEVICE_HUNG)";
    else if (hr == E_OUTOFMEMORY) s += L" (E_OUTOFMEMORY)";
    else if (hr == E_INVALIDARG) s += L" (E_INVALIDARG)";
    else if (hr == DXGI_ERROR_UNSUPPORTED) s += L" (DXGI_ERROR_UNSUPPORTED)";
    return s;
}

static std::wstring timestamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[64];
    swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d.%03d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buf;
}

static void writeUtf8(HANDLE h, const std::wstring& text) {
    if (h == INVALID_HANDLE_VALUE || text.empty()) return;
    int need = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return;
    std::string utf8(need, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &utf8[0], need, nullptr, nullptr);
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
}

static void logLine(const std::wstring& msg) {
    std::wstring line = L"[" + timestamp() + L"] " + msg;
    if (g_allLog.size() > 500000) {
        size_t cut = g_allLog.find(L'\n', g_allLog.size() - 250000);
        if (cut != std::wstring::npos) g_allLog.erase(0, cut + 1);
    }
    g_allLog += line;
    g_allLog += L"\r\n";
    if (g_logFile != INVALID_HANDLE_VALUE) {
        // 逐行 WriteFile 已进入系统缓存，其他程序可立即读到；不要每行 FlushFileBuffers：
        // 在 PocketNT / 移动存储上强制落盘会阻塞 150~300ms，污染每秒统计的 max 帧耗时。
        writeUtf8(g_logFile, line + L"\r\n");
    }
    // v4.3：测量期间禁止主窗口重绘。PocketNT 上 250% 缩放整窗 GDI+ 绘制约 0.5~1.5s，
    // 若在帧间触发，单线程主循环会把重绘耗时全部算进帧间隔，表现为全程约 1 FPS。
    if (g_main && !g_running) InvalidateRect(g_main, nullptr, FALSE);
}

static void logf(const wchar_t* fmt, ...) {
    wchar_t buf[1200];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    logLine(buf);
}

static void flushLogFile() {
    if (g_logFile != INVALID_HANDLE_VALUE) FlushFileBuffers(g_logFile);
}

static bool openLogFile() {
    wchar_t exePath[2048];
    DWORD n = GetModuleFileNameW(nullptr, exePath, _countof(exePath));
    std::wstring exeDir = L".";
    if (n > 0) {
        std::wstring full(exePath, n);
        size_t pos = full.find_last_of(L"\\/");
        if (pos != std::wstring::npos) exeDir = full.substr(0, pos);
    }
    g_exeDir = exeDir;
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t name[128];
    swprintf_s(name, L"A825GpuSelfTest_%04d%02d%02d_%02d%02d%02d.log",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    auto tryDir = [&](const std::wstring& dir, bool createDir) -> bool {
        if (createDir) CreateDirectoryW(dir.c_str(), nullptr);
        std::wstring path = dir + L"\\" + name;
        HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            g_logFile = h;
            g_logDir = dir;
            g_logPath = path;
            return true;
        }
        return false;
    };

    if (tryDir(exeDir, false)) return true;
    wchar_t localApp[MAX_PATH];
    DWORD m = GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);
    if (m > 0 && m < MAX_PATH) {
        std::wstring dir = std::wstring(localApp) + L"\\A825GpuSelfTest";
        if (tryDir(dir, true)) return true;
    }
    g_logDir = exeDir;
    return false;
}

static void closeLogFile() {
    if (g_logFile != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(g_logFile);
        CloseHandle(g_logFile);
        g_logFile = INVALID_HANDLE_VALUE;
    }
}



// ---------------- v4.14: CPU 占用采样（验证 GPU 满载时 CPU 是否真的空闲） ----------------
struct CpuSample {
    double wall = 0.0;
    bool procOk = false;
    bool threadOk = false;
    bool sysOk = false;
    ULONGLONG procTicks = 0;    // kernel+user, 100ns
    ULONGLONG threadTicks = 0;  // kernel+user, 100ns
    ULONGLONG sysIdle = 0;
    ULONGLONG sysTotal = 0;     // kernel+user, 100ns（kernel 含 idle）
};
static CpuSample g_cpuPrev = {};
static unsigned g_cpuCores = 1;
static bool g_cpuReady = false;
static bool g_jointStress = false;       // v4.15: CPU+GPU 联合压力（默认关，空闲时可切换）
static bool g_hotJoint = false;
static HANDLE g_cpuStressStop = nullptr;
static std::vector<HANDLE> g_cpuStressThreads;

static ULONGLONG ftToU64(const FILETIME& ft) {
    return ((ULONGLONG)ft.dwHighDateTime << 32) | (ULONGLONG)ft.dwLowDateTime;
}

static CpuSample sampleCpuNow() {
    CpuSample s;
    s.wall = nowSec();
    FILETIME c, e, k, u;
    if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
        s.procOk = true;
        s.procTicks = ftToU64(k) + ftToU64(u);
    }
    if (GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u)) {
        s.threadOk = true;
        s.threadTicks = ftToU64(k) + ftToU64(u);
    }
    FILETIME idle, kernel, user;
    if (GetSystemTimes(&idle, &kernel, &user)) {
        s.sysOk = true;
        s.sysIdle = ftToU64(idle);
        s.sysTotal = ftToU64(kernel) + ftToU64(user);
    }
    return s;
}

static void cpuSamplerInit() {
    SYSTEM_INFO si = {};
    GetSystemInfo(&si);
    g_cpuCores = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
    g_cpuPrev = sampleCpuNow();
    g_cpuReady = true;
    logf(L"[cpu] CPU 采样就绪: 逻辑核心=%u GetProcessTimes=%s GetThreadTimes=%s GetSystemTimes=%s",
         g_cpuCores,
         g_cpuPrev.procOk ? L"可用" : L"不可用",
         g_cpuPrev.threadOk ? L"可用" : L"不可用",
         g_cpuPrev.sysOk ? L"可用" : L"不可用");
}

static void resetCpuSampler() {
    g_cpuPrev = sampleCpuNow();
    g_cpuReady = true;
}

// 每秒写入 [cpu]：进程 CPU 毫秒/秒、按单核与全部逻辑核心折算的占用、当前主线程 CPU 毫秒/秒、
// GetSystemTimes 推得的系统总占用。GPU 基准中主线程绝大部分时间阻塞在 Present/驱动等待，
// 单核占用通常只有几个百分点（摊到多核后更低），用它和系统任务管理器交叉验证 CPU 是否真的空闲。
static void logCpuUsage(const wchar_t* tag) {
    if (!g_cpuReady) return;
    CpuSample cur = sampleCpuNow();
    double dt = cur.wall - g_cpuPrev.wall;
    if (dt < 0.05) { g_cpuPrev = cur; return; }
    double procMsPerSec = -1.0, oneCorePct = -1.0, allCorePct = -1.0;
    double threadMsPerSec = -1.0, threadPct = -1.0, sysPct = -1.0;
    if (cur.procOk && g_cpuPrev.procOk && cur.procTicks >= g_cpuPrev.procTicks) {
        double ds = (double)(cur.procTicks - g_cpuPrev.procTicks) / 1e7;  // seconds of CPU time
        procMsPerSec = ds * 1000.0 / dt;
        oneCorePct = ds / dt * 100.0;
        allCorePct = oneCorePct / (double)g_cpuCores;
    }
    if (cur.threadOk && g_cpuPrev.threadOk && cur.threadTicks >= g_cpuPrev.threadTicks) {
        double ds = (double)(cur.threadTicks - g_cpuPrev.threadTicks) / 1e7;
        threadMsPerSec = ds * 1000.0 / dt;
        threadPct = ds / dt * 100.0;
    }
    if (cur.sysOk && g_cpuPrev.sysOk && cur.sysTotal > g_cpuPrev.sysTotal &&
        cur.sysIdle >= g_cpuPrev.sysIdle) {
        double dtot = (double)(cur.sysTotal - g_cpuPrev.sysTotal);
        double didle = (double)(cur.sysIdle - g_cpuPrev.sysIdle);
        double busy = dtot - didle;
        if (busy < 0.0) busy = 0.0;
        sysPct = busy / dtot * 100.0;
    }
    auto fmtInt = [](double v) -> std::wstring {
        if (v < 0.0) return L"不可用";
        wchar_t b[48];
        swprintf_s(b, L"%.1f", v);
        return b;
    };
    logf(L"[cpu] %s: 进程CPU=%s ms/s (单核≈%s%% / 全系统≈%s%%) 主线程=%s ms/s (≈%s%%) 系统CPU=%s%% 逻辑核心=%u 采样=%.2fs",
         tag, fmtInt(procMsPerSec).c_str(), fmtInt(oneCorePct).c_str(), fmtInt(allCorePct).c_str(),
         fmtInt(threadMsPerSec).c_str(), fmtInt(threadPct).c_str(), fmtInt(sysPct).c_str(),
         g_cpuCores, dt);
    g_cpuPrev = cur;
}


// ---------------- v4.15: CPU+GPU 联合压力线程 ----------------
// 每个 CPU 压力线程跑整数哈希 + 浮点乘加，等待停止事件时每次只阻塞 0ms 检查；
// 设为低于正常优先级，让渲染线程/系统合成线程优先拿到 CPU，同时尽量吃满空闲核心。
static DWORD WINAPI cpuStressWorker(LPVOID param) {
    uintptr_t id = (uintptr_t)param;
    volatile uint64_t x = (uint64_t)id * 0x9E3779B97F4A7C15ULL + 0x123456789ULL;
    volatile float f = 1.0001f + (float)(id & 7u) * 0.0007f;
    while (g_cpuStressStop && WaitForSingleObject(g_cpuStressStop, 0) == WAIT_TIMEOUT) {
        for (int i = 0; i < 4096; ++i) {
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            x += 0x9E3779B97F4A7C15ULL;
            f = f * 1.0000005f + 0.0000003f;
            if (f > 1.5f) f = 1.0001f;
        }
    }
    return 0;
}

static void stopCpuStressWorkers() {
    if (!g_cpuStressThreads.empty()) {
        if (g_cpuStressStop) SetEvent(g_cpuStressStop);
        DWORD wr = WaitForMultipleObjects((DWORD)g_cpuStressThreads.size(), g_cpuStressThreads.data(), TRUE, 1500);
        bool timedOut = (wr == WAIT_TIMEOUT);
        for (HANDLE h : g_cpuStressThreads) {
            if (h) {
                if (timedOut) TerminateThread(h, 0);
                CloseHandle(h);
            }
        }
        g_cpuStressThreads.clear();
        if (timedOut) logLine(L"[joint] CPU 压力线程未在 1.5s 内退出，已强制终止");
        else logLine(L"[joint] CPU 压力线程已全部停止");
    }
    if (g_cpuStressStop) {
        CloseHandle(g_cpuStressStop);
        g_cpuStressStop = nullptr;
    }
}

static void startCpuStressWorkers() {
    stopCpuStressWorkers();
    if (!g_jointStress) {
        logLine(L"[joint] CPU+GPU 联合压力=关（纯 GPU 测试）");
        return;
    }
    unsigned cores = g_cpuCores;
    if (cores < 1) {
        SYSTEM_INFO si = {};
        GetSystemInfo(&si);
        cores = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
    }
    unsigned want = cores > 1 ? cores - 1 : 1;  // 留 1 个核心给渲染/系统
    if (want > 32) want = 32;
    g_cpuStressStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_cpuStressStop) {
        logLine(L"[joint] 创建 CPU 压力停止事件失败");
        return;
    }
    for (unsigned i = 0; i < want; ++i) {
        DWORD tid = 0;
        HANDLE h = CreateThread(nullptr, 0, cpuStressWorker, (LPVOID)(uintptr_t)(i + 1), 0, &tid);
        if (!h) {
            logf(L"[joint] CPU 压力线程 %u 创建失败: %lu", i + 1, (unsigned long)GetLastError());
            break;
        }
        SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);
        g_cpuStressThreads.push_back(h);
    }
    if (g_cpuStressThreads.empty()) {
        CloseHandle(g_cpuStressStop);
        g_cpuStressStop = nullptr;
        logLine(L"[joint] CPU 压力线程全部创建失败");
        return;
    }
    logf(L"[joint] CPU+GPU 联合压力已启动: CPU 压力线程=%zu (逻辑核心=%u, 优先级=低于正常), 与 GPU 渲染并行运行",
         g_cpuStressThreads.size(), cores);
}

static void toggleJointStress() {
    if (g_running) return;
    g_jointStress = !g_jointStress;
    logf(L"[joint] CPU+GPU 联合压力开关=%s（%s；按 J 或点击任务序列标题右侧开关切换）",
         g_jointStress ? L"开" : L"关",
         g_jointStress ? L"开始测试时启动 CPU 压力线程与 GPU 并行" : L"仅运行纯 GPU 负载");
    if (g_main) InvalidateRect(g_main, nullptr, FALSE);
}

// ---------------- v4.12: 驱动约束日志 + KGSL 频率采样 ----------------
// r7 诊断驱动把 Mesa 约束日志写入 PocketNT 应用 files 目录下的 a825_driver.log；
// PocketNT 把 Z: 映射到主机根 /，因此 Win32 侧可直接读取该文件与 pocketnt.log 的 GPU 行。
// 同时 best-effort 读取 Z:\sys\class\kgsl\kgsl-3d0 的当前/上限频率，把频率变化写进自测日志。
static std::vector<std::wstring> g_driverSeenLines;
static std::vector<std::wstring> g_driverLoggedSources;
static bool g_driverAnyFound = false;
static bool g_driverSummaryPrinted = false;
static int g_driverLinesLogged = 0;
static int g_drvTagMaxAll = 0, g_drvTag85Prio = 0, g_drvTag85 = 0;
static int g_drvPrioOk = 0, g_drvPrioFail = 0;
static int g_drvPwrOkMax = 0, g_drvPwrOk85 = 0, g_drvPwrFail = 0;
static int g_drvFlagRej = 0, g_drvBareRetry = 0;

static bool g_kgslProbed = false;
static bool g_kgslOk = false;
static int g_kgslSamples = 0;
static double g_kgslMinKhz = 1e18;
static double g_kgslPeakKhz = 0.0;
static double g_kgslSumKhz = 0.0;
static double g_kgslMaxKhz = 0.0;

static std::wstring trimWide(std::wstring s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) a++;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) b--;
    return s.substr(a, b - a);
}

static bool readHostText(const std::wstring& path, std::wstring& out, size_t maxBytes) {
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz = {};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0) { CloseHandle(h); return false; }
    long long start = 0;
    if ((unsigned long long)sz.QuadPart > (unsigned long long)maxBytes)
        start = sz.QuadPart - (long long)maxBytes;
    LARGE_INTEGER pos; pos.QuadPart = start;
    SetFilePointerEx(h, pos, nullptr, FILE_BEGIN);
    size_t want = (size_t)(sz.QuadPart - start);
    std::string bytes(want, '\0');
    DWORD got = 0;
    BOOL ok = ReadFile(h, &bytes[0], (DWORD)want, &got, nullptr);
    CloseHandle(h);
    if (!ok || got == 0) return false;
    bytes.resize(got);
    if (start > 0) {
        size_t nl = bytes.find('\n');
        if (nl == std::string::npos) return false;
        bytes.erase(0, nl + 1);
    }
    if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF &&
        (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF)
        bytes.erase(0, 3);
    int need = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), nullptr, 0);
    if (need <= 0) return false;
    out.resize((size_t)need);
    MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), &out[0], need);
    out.erase(std::remove(out.begin(), out.end(), L'\r'), out.end());
    return !out.empty();
}

static bool isGpuKernelLogLine(const std::wstring& line) {
    return line.find(L"[vk-loader]") != std::wstring::npos ||
           line.find(L"[gpu]") != std::wstring::npos ||
           line.find(L"a825_kgsl_") != std::wstring::npos ||
           line.find(L"KGSL") != std::wstring::npos ||
           line.find(L"Turnip") != std::wstring::npos ||
           line.find(L"Adreno") != std::wstring::npos;
}

static void classifyDriverLine(const std::wstring& line) {
    if (line.find(L"a825_kgsl_pwrmax_prio:") != std::wstring::npos) g_drvTagMaxAll++;
    if (line.find(L"a825_kgsl_pwr85_prio:") != std::wstring::npos) g_drvTag85Prio++;
    if (line.find(L"a825_kgsl_pwr85:") != std::wstring::npos) g_drvTag85++;
    if (line.find(L"created with priority 8") != std::wstring::npos) g_drvPrioOk++;
    if (line.find(L"priority 8 context flags rejected") != std::wstring::npos) g_drvPrioFail++;
    if (line.find(L"GPU max clock constraint set") != std::wstring::npos) g_drvPwrOkMax++;
    if (line.find(L"85% GPU clock constraint set") != std::wstring::npos) g_drvPwrOk85++;
    if (line.find(L"KGSL_PROP_PWR_CONSTRAINT") != std::wstring::npos &&
        line.find(L"failed") != std::wstring::npos) g_drvPwrFail++;
    if (line.find(L"KGSL_CONTEXT_PWR_CONSTRAINT rejected") != std::wstring::npos) g_drvFlagRej++;
    if (line.find(L"retrying bare context") != std::wstring::npos) g_drvBareRetry++;
}

static void ingestOneDriverFile(const wchar_t* label, const std::wstring& path,
                                bool filterGpuOnly, size_t maxBytes, int maxLines) {
    std::wstring content;
    if (!readHostText(path, content, maxBytes)) return;
    if (std::find(g_driverLoggedSources.begin(), g_driverLoggedSources.end(), path) ==
        g_driverLoggedSources.end()) {
        g_driverLoggedSources.push_back(path);
        logf(L"[driver] 读取诊断源: %s — %s", label, path.c_str());
    }
    g_driverAnyFound = true;
    std::vector<std::wstring> lines;
    size_t pos = 0;
    while (pos <= content.size()) {
        size_t nl = content.find(L'\n', pos);
        std::wstring line = (nl == std::wstring::npos) ? content.substr(pos)
                                                       : content.substr(pos, nl - pos);
        line = trimWide(line);
        if (!line.empty()) lines.push_back(line);
        if (nl == std::wstring::npos) break;
        pos = nl + 1;
    }
    int first = (int)lines.size() > maxLines ? (int)lines.size() - maxLines : 0;
    for (int i = first; i < (int)lines.size(); ++i) {
        std::wstring line = lines[(size_t)i];
        if (filterGpuOnly && !isGpuKernelLogLine(line)) continue;
        if (line.size() > 400) line.resize(400);
        if (std::find(g_driverSeenLines.begin(), g_driverSeenLines.end(), line) !=
            g_driverSeenLines.end()) continue;
        g_driverSeenLines.push_back(line);
        classifyDriverLine(line);
        logf(L"[driver] %s", line.c_str());
        g_driverLinesLogged++;
    }
}

static void logDriverSummary(const wchar_t* when) {
    if (!g_driverAnyFound) {
        logLine(L"[driver] 未发现可读的驱动诊断日志：需 r7 诊断驱动写出 a825_driver.log（PocketNT 应用 files 目录），或运行环境提供 Z: 盘读取 pocketnt.log");
        return;
    }
    std::wstring variant = L"未识别（可能为未打补丁驱动）";
    if (g_drvTagMaxAll > 0) variant = L"r6/满频+高优先级";
    else if (g_drvTag85Prio > 0) variant = L"r5/85%+高优先级";
    else if (g_drvTag85 > 0) variant = L"r4/85%";
    std::wstring prio = g_drvPrioOk > 0 ? L"已接受" :
                        (g_drvPrioFail > 0 ? L"被拒" : L"未见");
    std::wstring pwr = g_drvPwrOkMax > 0 ? L"满频成功" :
                       (g_drvPwrOk85 > 0 ? L"85% 成功" :
                        (g_drvPwrFail > 0 ? L"失败" : L"未见"));
    std::wstring s = L"[driver] 约束汇总(";
    s += when;
    s += L"): 驱动变体=" + variant;
    s += L" | 高优先级=" + prio;
    s += L" | 频率约束=" + pwr;
    s += L" | PWR 标志被拒=" + std::to_wstring(g_drvFlagRej);
    s += L" 裸上下文回退=" + std::to_wstring(g_drvBareRetry);
    s += L" 日志行=" + std::to_wstring(g_driverLinesLogged);
    logLine(s);
}

static void ingestDriverLogs(const wchar_t* when) {
    int before = g_driverLinesLogged;
    ingestOneDriverFile(L"驱动约束日志", g_exeDir + L"\\a825_driver.log", false, 96 * 1024, 120);
    ingestOneDriverFile(L"驱动约束日志", L"Z:\\data\\data\\com.pocketnt.app\\files\\a825_driver.log", false, 96 * 1024, 120);
    ingestOneDriverFile(L"PocketNT 内核日志", L"Z:\\data\\data\\com.pocketnt.app\\files\\pocketnt.log", true, 256 * 1024, 60);
    if (g_driverLinesLogged > before || !g_driverSummaryPrinted) {
        logDriverSummary(when);
        g_driverSummaryPrinted = true;
    }
}

static bool readKgslNumber(const std::wstring& path, double& khz) {
    std::wstring t;
    if (!readHostText(path, t, 128)) return false;
    t = trimWide(t);
    const wchar_t* p = t.c_str();
    while (*p && !iswdigit(*p) && *p != L'-') ++p;
    if (!*p) return false;
    wchar_t* end = nullptr;
    double v = wcstod(p, &end);
    if (end == p) return false;
    if (v > 1.0e7) v /= 1000.0; // gpuclk 可能是 Hz，统一成 kHz
    khz = v;
    return true;
}

static bool readKgslClock(double& curKhz, double& maxKhz) {
    static const wchar_t* kCur[] = {
        L"Z:\\sys\\class\\kgsl\\kgsl-3d0\\gpuclk",
        L"Z:\\sys\\class\\kgsl\\kgsl-3d0\\devfreq\\cur_freq",
    };
    curKhz = 0.0;
    maxKhz = 0.0;
    bool got = false;
    for (const wchar_t* p : kCur) {
        if (readKgslNumber(p, curKhz)) { got = true; break; }
    }
    if (!got) return false;
    readKgslNumber(L"Z:\\sys\\class\\kgsl\\kgsl-3d0\\devfreq\\max_freq", maxKhz);
    return true;
}

static void sampleKgslClock(const wchar_t* tag) {
    double cur = 0.0, maxKhz = 0.0;
    bool ok = readKgslClock(cur, maxKhz);
    if (!g_kgslProbed) {
        g_kgslProbed = true;
        if (ok) {
            g_kgslOk = true;
            std::wstring gov;
            readHostText(L"Z:\\sys\\class\\kgsl\\kgsl-3d0\\devfreq\\governor", gov, 128);
            gov = trimWide(gov);
            logf(L"[kgsl] 频率日志通道就绪: Z:\\sys\\class\\kgsl\\kgsl-3d0 (governor=%s)",
                 gov.empty() ? L"-" : gov.c_str());
        } else {
            g_kgslOk = false;
            logLine(L"[kgsl] 频率日志不可用：无法经 Z:\\sys\\class\\kgsl\\kgsl-3d0 读取当前频率（SELinux 限制或路径不存在），仅保留驱动日志与测试统计");
            return;
        }
    }
    if (!g_kgslOk || !ok) return;
    g_kgslSamples++;
    g_kgslSumKhz += cur;
    if (cur < g_kgslMinKhz) g_kgslMinKhz = cur;
    if (cur > g_kgslPeakKhz) g_kgslPeakKhz = cur;
    if (maxKhz > 0.0) g_kgslMaxKhz = maxKhz;
    if (maxKhz > 0.0) {
        logf(L"[kgsl] %s: GPU 当前 %.0f MHz / 上限 %.0f MHz（采样 %d）",
             tag, cur / 1000.0, maxKhz / 1000.0, g_kgslSamples);
    } else {
        logf(L"[kgsl] %s: GPU 当前 %.0f MHz（采样 %d）", tag, cur / 1000.0, g_kgslSamples);
    }
}

static void logKgslSummary() {
    if (!g_kgslOk || g_kgslSamples <= 0) return;
    double avg = g_kgslSumKhz / (double)g_kgslSamples;
    if (g_kgslMaxKhz > 0.0) {
        logf(L"[kgsl] 全程采样 %d 次: 最低=%.0f MHz 最高=%.0f MHz 平均=%.0f MHz 上限=%.0f MHz",
             g_kgslSamples, g_kgslMinKhz / 1000.0, g_kgslPeakKhz / 1000.0,
             avg / 1000.0, g_kgslMaxKhz / 1000.0);
    } else {
        logf(L"[kgsl] 全程采样 %d 次: 最低=%.0f MHz 最高=%.0f MHz 平均=%.0f MHz",
             g_kgslSamples, g_kgslMinKhz / 1000.0, g_kgslPeakKhz / 1000.0, avg / 1000.0);
    }
}

static const wchar_t* featureLevelName(D3D_FEATURE_LEVEL fl) {
    switch (fl) {
        case D3D_FEATURE_LEVEL_11_1: return L"11_1";
        case D3D_FEATURE_LEVEL_11_0: return L"11_0";
        case D3D_FEATURE_LEVEL_10_1: return L"10_1";
        case D3D_FEATURE_LEVEL_10_0: return L"10_0";
        default: return L"unknown";
    }
}

static void updateHeader(const std::wstring& state) {
    g_statusText = state;
    if (g_main && !g_running) InvalidateRect(g_main, nullptr, FALSE);
}

static void showToast(const std::wstring& text) {
    if (!g_main) return;
    ULONGLONG now = GetTickCount64();
    // Same message still on screen: do not re-stack (FeelCurve toast-exit dedupe rule).
    if (text == g_toastText && now < g_toastUntil) return;
    g_toastText = text;
    g_toastStart = now;
    g_toastUntil = now + kToastEnterMs + kToastDwellMs;
    kickUiAnimation();
    if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
}

// ---------------- v4.16 fullscreen HUD ----------------
// D3D11 texture HUD: GDI draws a compact translucent strip into a cached 32-bit DIB,
// then uploads it into a dynamic BGRA texture and blits it over the backbuffer with
// the existing fullscreen-triangle VS + PSCopy + alpha blend. Refresh is 1 Hz (matching
// [stat]); its CPU cost is subtracted from the next frame interval so the benchmark
// numbers keep measuring the GPU scene, not the HUD.
static void releaseHudResources() {
    if (g_hudSrv) { g_hudSrv->Release(); g_hudSrv = nullptr; }
    if (g_hudTex) { g_hudTex->Release(); g_hudTex = nullptr; }
    if (g_hudBlend) { g_hudBlend->Release(); g_hudBlend = nullptr; }
    if (g_hudDC) {
        if (g_hudOldBmp) { SelectObject(g_hudDC, g_hudOldBmp); g_hudOldBmp = nullptr; }
        if (g_hudBmp) { DeleteObject(g_hudBmp); g_hudBmp = nullptr; }
        DeleteDC(g_hudDC);
        g_hudDC = nullptr;
    }
    if (g_hudFont) { DeleteObject(g_hudFont); g_hudFont = nullptr; }
    g_hudBits = nullptr;
    g_hudTexW = 0;
    g_hudTexH = 0;
    g_hudFontPx = 0;
    g_hudDirty = true;
}

static bool ensureHudResources() {
    if (!g_device || !g_context) return false;
    int margin = std::max(12, S(10));
    int availW = std::max(200, (int)g_backW - margin * 2);
    int availH = std::max(30, (int)g_backH - margin * 2);
    int baseW = std::max(400, S(420));
    int w = std::min(availW, std::min(1080, baseW));
    int h = std::min(availH, std::min(128, std::max(40, std::min(S(46), (int)g_backH / 10))));
    if (w < 64) w = 64;
    if (h < 24) h = 24;
    if (g_hudTex && g_hudSrv && g_hudBlend && g_hudDC && g_hudFont && g_hudTexW == w && g_hudTexH == h)
        return true;
    releaseHudResources();

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;  // top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    g_hudDC = CreateCompatibleDC(nullptr);
    if (!g_hudDC) return false;
    g_hudBmp = CreateDIBSection(g_hudDC, &bmi, DIB_RGB_COLORS, &g_hudBits, nullptr, 0);
    if (!g_hudBmp || !g_hudBits) { releaseHudResources(); return false; }
    g_hudOldBmp = SelectObject(g_hudDC, g_hudBmp);

    g_hudFontPx = std::max(14, (int)(h * 0.40f));
    g_hudFont = CreateFontW(-g_hudFontPx, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!g_hudFont) {
        g_hudFont = CreateFontW(-g_hudFontPx, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, nullptr);
    }

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = (UINT)w;
    td.Height = (UINT)h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DYNAMIC;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(g_device->CreateTexture2D(&td, nullptr, &g_hudTex))) { releaseHudResources(); return false; }
    if (FAILED(g_device->CreateShaderResourceView(g_hudTex, nullptr, &g_hudSrv))) { releaseHudResources(); return false; }

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(g_device->CreateBlendState(&bd, &g_hudBlend))) { releaseHudResources(); return false; }

    g_hudTexW = w;
    g_hudTexH = h;
    g_hudDirty = true;
    return true;
}

static void updateHudTexture() {
    if (!g_hudDC || !g_hudBits || !g_hudTex || !g_context || g_hudTexW <= 0 || g_hudTexH <= 0) return;
    double t0 = nowSec();
    const int W = g_hudTexW;
    const int H = g_hudTexH;
    unsigned char* px = (unsigned char*)g_hudBits;
    // BGRA bytes: panel RGB(8,13,10) with alpha 212; left accent bar RGB(255,138,61).
    const int barW = std::max(3, H / 12);
    for (int y = 0; y < H; ++y) {
        unsigned char* row = px + (size_t)y * (size_t)W * 4;
        for (int x = 0; x < W; ++x) {
            if (x < barW) {
                row[x * 4 + 0] = 61; row[x * 4 + 1] = 138; row[x * 4 + 2] = 255; row[x * 4 + 3] = 255;
            } else {
                row[x * 4 + 0] = 10; row[x * 4 + 1] = 13; row[x * 4 + 2] = 8; row[x * 4 + 3] = 212;
            }
        }
    }
    HGDIOBJ oldFont = g_hudFont ? SelectObject(g_hudDC, g_hudFont) : nullptr;
    SetBkMode(g_hudDC, TRANSPARENT);
    int padL = barW + std::max(10, H / 5);
    int padR = std::max(8, H / 7);
    RECT tr = {padL, 0, W - padR, H};
    wchar_t line[224];
    int taskIdx = g_hudTaskShown;
    if (taskIdx < 0 || taskIdx >= kTestTaskCount) taskIdx = 0;
    const wchar_t* taskName = kTestTasks[taskIdx].name;
    if (g_hudFpsShown > 0.0) {
        swprintf_s(line, L"FPS %.1f   帧 %llu   %02d/%d %s%s",
                   g_hudFpsShown, g_hudFramesShown, taskIdx + 1, kTestTaskCount, taskName,
                   g_hudJointShown ? L"  联合" : L"");
    } else {
        swprintf_s(line, L"FPS --   帧 %llu   %02d/%d %s%s",
                   g_hudFramesShown, taskIdx + 1, kTestTaskCount, taskName,
                   g_hudJointShown ? L"  联合" : L"");
    }
    SetTextColor(g_hudDC, RGB(238, 244, 238));
    DrawTextW(g_hudDC, line, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (oldFont) SelectObject(g_hudDC, oldFont);
    // GDI writes BGRX and may zero the alpha byte; restore alpha so bg blends and text stays opaque.
    for (int y = 0; y < H; ++y) {
        unsigned char* row = px + (size_t)y * (size_t)W * 4;
        for (int x = 0; x < W; ++x) {
            unsigned char b = row[x * 4 + 0], g = row[x * 4 + 1], r = row[x * 4 + 2];
            bool isBg = (r == 8 && g == 13 && b == 10);
            row[x * 4 + 3] = isBg ? 212 : 255;
        }
    }
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (SUCCEEDED(g_context->Map(g_hudTex, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        for (int y = 0; y < H; ++y) {
            memcpy((unsigned char*)mapped.pData + (size_t)y * mapped.RowPitch,
                   px + (size_t)y * (size_t)W * 4, (size_t)W * 4);
        }
        g_context->Unmap(g_hudTex, 0);
    }
    g_hudDirty = false;
    g_hudCostMs += (nowSec() - t0) * 1000.0;
}

static void resetHudState() {
    g_hudFpsShown = 0.0;
    g_hudFramesShown = (unsigned long long)g_frames;
    g_hudTaskShown = g_taskIndex >= 0 ? g_taskIndex : 0;
    g_hudJointShown = g_jointStress;
    g_hudCostMs = 0.0;
    g_hudDirty = true;
}

static void drawHudOverlay() {
    if (!g_fullscreenTest || !g_context || !g_rtv || !g_hudTex || !g_hudSrv || !g_hudBlend ||
        !g_vs || !g_psCopy || !g_samp || g_hudTexW <= 0 || g_hudTexH <= 0) return;
    if (g_hudDirty) updateHudTexture();
    if (!g_hudSrv) return;
    double t0 = nowSec();
    int margin = std::max(12, S(10));
    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = (float)margin;
    vp.TopLeftY = (float)margin;
    vp.Width = (float)g_hudTexW;
    vp.Height = (float)g_hudTexH;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    g_context->RSSetViewports(1, &vp);
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_context->IASetInputLayout(nullptr);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_context->VSSetShader(g_vs, nullptr, 0);
    g_context->PSSetShader(g_psCopy, nullptr, 0);
    ID3D11ShaderResourceView* srv = g_hudSrv;
    g_context->PSSetShaderResources(0, 1, &srv);
    g_context->PSSetSamplers(0, 1, &g_samp);
    g_context->OMSetBlendState(g_hudBlend, nullptr, 0xffffffff);
    g_context->Draw(3, 0);
    g_context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    ID3D11ShaderResourceView* nullSrv = nullptr;
    g_context->PSSetShaderResources(0, 1, &nullSrv);
    g_hudCostMs += (nowSec() - t0) * 1000.0;
}

// ---------------- D3D11 ----------------
static void releaseOffscreen() {
    if (g_offSrv) { g_offSrv->Release(); g_offSrv = nullptr; }
    if (g_offRtv) { g_offRtv->Release(); g_offRtv = nullptr; }
    if (g_offTex) { g_offTex->Release(); g_offTex = nullptr; }
}

static void releaseVramResources() {
    if (g_vramStaging) { g_vramStaging->Release(); g_vramStaging = nullptr; }
    if (g_vramSrv) { g_vramSrv->Release(); g_vramSrv = nullptr; }
    if (g_vramRtv) { g_vramRtv->Release(); g_vramRtv = nullptr; }
    if (g_vramTex) { g_vramTex->Release(); g_vramTex = nullptr; }
    g_vramReady = false;
}

static HRESULT createVramResources() {
    if (!g_device) return E_FAIL;
    if (g_vramReady && g_vramTex && g_vramRtv && g_vramSrv && g_vramStaging) return S_OK;
    releaseVramResources();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = kVramSize;
    td.Height = kVramSize;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = g_device->CreateTexture2D(&td, nullptr, &g_vramTex);
    if (FAILED(hr)) { releaseVramResources(); return hr; }
    hr = g_device->CreateRenderTargetView(g_vramTex, nullptr, &g_vramRtv);
    if (FAILED(hr)) { releaseVramResources(); return hr; }
    D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = td.Format;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = 1;
    hr = g_device->CreateShaderResourceView(g_vramTex, &sd, &g_vramSrv);
    if (FAILED(hr)) { releaseVramResources(); return hr; }
    D3D11_TEXTURE2D_DESC st = td;
    st.Usage = D3D11_USAGE_STAGING;
    st.BindFlags = 0;
    st.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    st.MiscFlags = 0;
    hr = g_device->CreateTexture2D(&st, nullptr, &g_vramStaging);
    if (FAILED(hr)) { releaseVramResources(); return hr; }
    g_vramReady = true;
    return S_OK;
}

// ---------------- v3.1 3D math & resources ----------------
static Mat4 matIdentity() {
    Mat4 r = {};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

static Mat4 matMul(const Mat4& a, const Mat4& b) {
    Mat4 c = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            c.m[i * 4 + j] = a.m[i * 4 + 0] * b.m[0 * 4 + j] +
                             a.m[i * 4 + 1] * b.m[1 * 4 + j] +
                             a.m[i * 4 + 2] * b.m[2 * 4 + j] +
                             a.m[i * 4 + 3] * b.m[3 * 4 + j];
        }
    }
    return c;
}

static Mat4 matTranslation(float x, float y, float z) {
    Mat4 r = matIdentity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

static Mat4 matScale(float s) {
    Mat4 r = matIdentity();
    r.m[0] = r.m[5] = r.m[10] = s;
    return r;
}

static Mat4 matRotX(float a) {
    Mat4 r = matIdentity();
    float c = cosf(a), s = sinf(a);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}

static Mat4 matRotY(float a) {
    Mat4 r = matIdentity();
    float c = cosf(a), s = sinf(a);
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}

// Left-handed look-at, row-vector convention (v * M).
static Mat4 matLookAtLH(float ex, float ey, float ez, float tx, float ty, float tz) {
    float zx = tx - ex, zy = ty - ey, zz = tz - ez;
    float zl = sqrtf(zx * zx + zy * zy + zz * zz);
    if (zl < 1e-6f) { zx = 0.0f; zy = 0.0f; zz = 1.0f; }
    else { zx /= zl; zy /= zl; zz /= zl; }
    // x = normalize(cross(up=(0,1,0), z))
    float xx = zz, xy = 0.0f, xz = -zx;
    float xl = sqrtf(xx * xx + xy * xy + xz * xz);
    if (xl < 1e-6f) { xx = 1.0f; xy = 0.0f; xz = 0.0f; }
    else { xx /= xl; xy /= xl; xz /= xl; }
    // y = cross(z, x)
    float yx = zy * xz - zz * xy;
    float yy = zz * xx - zx * xz;
    float yz = zx * xy - zy * xx;
    Mat4 r = {};
    r.m[0] = xx; r.m[1] = yx; r.m[2] = zx; r.m[3] = 0.0f;
    r.m[4] = xy; r.m[5] = yy; r.m[6] = zy; r.m[7] = 0.0f;
    r.m[8] = xz; r.m[9] = yz; r.m[10] = zz; r.m[11] = 0.0f;
    r.m[12] = -(xx * ex + xy * ey + xz * ez);
    r.m[13] = -(yx * ex + yy * ey + yz * ez);
    r.m[14] = -(zx * ex + zy * ey + zz * ez);
    r.m[15] = 1.0f;
    return r;
}

// Left-handed perspective projection, row-vector convention (v * M), depth 0..1.
static Mat4 matPerspectiveLH(float fovYRad, float aspect, float zn, float zf) {
    Mat4 r = {};
    float ys = 1.0f / tanf(fovYRad * 0.5f);
    float xs = ys / (aspect > 0.001f ? aspect : 1.0f);
    r.m[0] = xs;
    r.m[5] = ys;
    r.m[10] = zf / (zf - zn);
    r.m[11] = 1.0f;
    r.m[14] = -zn * zf / (zf - zn);
    return r;
}

static void releaseDepth3D() {
    if (g_dsv3d) { g_dsv3d->Release(); g_dsv3d = nullptr; }
    if (g_depth3dTex) { g_depth3dTex->Release(); g_depth3dTex = nullptr; }
}

static HRESULT createDepth3DTarget() {
    releaseDepth3D();
    if (!g_device || g_backW == 0 || g_backH == 0) return E_FAIL;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = g_backW;
    d.Height = g_backH;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    HRESULT hr = g_device->CreateTexture2D(&d, nullptr, &g_depth3dTex);
    if (FAILED(hr)) { releaseDepth3D(); return hr; }
    D3D11_DEPTH_STENCIL_VIEW_DESC dv = {};
    dv.Format = d.Format;
    dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    dv.Texture2D.MipSlice = 0;
    hr = g_device->CreateDepthStencilView(g_depth3dTex, &dv, &g_dsv3d);
    if (FAILED(hr)) { releaseDepth3D(); return hr; }
    return S_OK;
}

static void release3DResources() {
    if (g_rs3d) { g_rs3d->Release(); g_rs3d = nullptr; }
    if (g_cb3d) { g_cb3d->Release(); g_cb3d = nullptr; }
    if (g_inst3d) { g_inst3d->Release(); g_inst3d = nullptr; }
    if (g_ib3d) { g_ib3d->Release(); g_ib3d = nullptr; }
    if (g_vb3d) { g_vb3d->Release(); g_vb3d = nullptr; }
    if (g_il3d) { g_il3d->Release(); g_il3d = nullptr; }
    if (g_ps3d) { g_ps3d->Release(); g_ps3d = nullptr; }
    if (g_vs3d) { g_vs3d->Release(); g_vs3d = nullptr; }
    releaseDepth3D();
    g_3dReady = false;
}

static HRESULT create3DResources() {
    if (!g_device) return E_FAIL;
    HRESULT hr = S_OK;
    hr = g_device->CreateVertexShader(g_VS3DShader, sizeof(g_VS3DShader), nullptr, &g_vs3d);
    if (FAILED(hr)) return hr;
    hr = g_device->CreatePixelShader(g_PS3DShader, sizeof(g_PS3DShader), nullptr, &g_ps3d);
    if (FAILED(hr)) return hr;

    D3D11_INPUT_ELEMENT_DESC elems[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"TEXCOORD", 4, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"TEXCOORD", 5, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 64, D3D11_INPUT_PER_INSTANCE_DATA, 1},
    };
    hr = g_device->CreateInputLayout(elems, ARRAYSIZE(elems), g_VS3DShader, sizeof(g_VS3DShader), &g_il3d);
    if (FAILED(hr)) return hr;

    // Torus mesh (major radius 1.0, minor 0.36), smooth normals + UV.
    const float kPi = 3.14159265358979323846f;
    const float kMajor = 1.0f;
    const float kMinor = 0.36f;
    std::vector<V3D> verts;
    verts.reserve((size_t)(k3dNu + 1) * (k3dNv + 1));
    for (int i = 0; i <= k3dNu; ++i) {
        float u = (float)i / (float)k3dNu * 2.0f * kPi;
        float cu = cosf(u), su = sinf(u);
        for (int j = 0; j <= k3dNv; ++j) {
            float v = (float)j / (float)k3dNv * 2.0f * kPi;
            float cv = cosf(v), sv = sinf(v);
            V3D vv;
            vv.px = (kMajor + kMinor * cv) * cu;
            vv.py = kMinor * sv;
            vv.pz = (kMajor + kMinor * cv) * su;
            vv.nx = cv * cu;
            vv.ny = sv;
            vv.nz = cv * su;
            vv.u = (float)i / (float)k3dNu;
            vv.v = (float)j / (float)k3dNv;
            verts.push_back(vv);
        }
    }
    std::vector<unsigned int> idx;
    idx.reserve((size_t)k3dNu * k3dNv * 6);
    for (int i = 0; i < k3dNu; ++i) {
        for (int j = 0; j < k3dNv; ++j) {
            unsigned int a = (unsigned int)(i * (k3dNv + 1) + j);
            unsigned int b = (unsigned int)((i + 1) * (k3dNv + 1) + j);
            unsigned int c = (unsigned int)((i + 1) * (k3dNv + 1) + j + 1);
            unsigned int d = (unsigned int)(i * (k3dNv + 1) + j + 1);
            idx.push_back(a); idx.push_back(b); idx.push_back(c);
            idx.push_back(a); idx.push_back(c); idx.push_back(d);
        }
    }
    g_indexCount3d = (UINT)idx.size();

    D3D11_BUFFER_DESC vb = {};
    vb.Usage = D3D11_USAGE_IMMUTABLE;
    vb.ByteWidth = (UINT)(verts.size() * sizeof(V3D));
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vbInit = { verts.data(), 0, 0 };
    hr = g_device->CreateBuffer(&vb, &vbInit, &g_vb3d);
    if (FAILED(hr)) return hr;

    D3D11_BUFFER_DESC ib = {};
    ib.Usage = D3D11_USAGE_IMMUTABLE;
    ib.ByteWidth = (UINT)(idx.size() * sizeof(unsigned int));
    ib.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA ibInit = { idx.data(), 0, 0 };
    hr = g_device->CreateBuffer(&ib, &ibInit, &g_ib3d);
    if (FAILED(hr)) return hr;

    D3D11_BUFFER_DESC inst = {};
    inst.Usage = D3D11_USAGE_DYNAMIC;
    inst.ByteWidth = (UINT)(sizeof(I3D) * k3dInstances);
    inst.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    inst.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = g_device->CreateBuffer(&inst, nullptr, &g_inst3d);
    if (FAILED(hr)) return hr;

    D3D11_BUFFER_DESC cb = {};
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.ByteWidth = (UINT)((sizeof(Scene3DCB) + 15) & ~15u);
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = g_device->CreateBuffer(&cb, nullptr, &g_cb3d);
    if (FAILED(hr)) return hr;

    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.FrontCounterClockwise = FALSE;
    rs.DepthClipEnable = TRUE;
    rs.MultisampleEnable = FALSE;
    hr = g_device->CreateRasterizerState(&rs, &g_rs3d);
    if (FAILED(hr)) return hr;

    logf(L"[d3d] 3D 场景资源: 环面网格 %dx%d 顶点=%zu 索引=%u 三角形=%u 实例=%u (VB/IB/实例缓冲/D24S8 深度缓冲)",
         k3dNu, k3dNv, verts.size(), g_indexCount3d, g_indexCount3d / 3, k3dInstances);
    g_3dReady = true;
    return S_OK;
}

static void cleanupD3D() {
    g_d3dOk = false;
    if (g_context) g_context->ClearState();
    release3DResources();
    releaseOffscreen();
    releaseVramResources();
    releaseHudResources();
    if (g_cb) { g_cb->Release(); g_cb = nullptr; }
    if (g_csProbe) { g_csProbe->Release(); g_csProbe = nullptr; }
    if (g_psPattern) { g_psPattern->Release(); g_psPattern = nullptr; }
    if (g_psCity) { g_psCity->Release(); g_psCity = nullptr; }
    if (g_psSpace) { g_psSpace->Release(); g_psSpace = nullptr; }
    if (g_psNebula) { g_psNebula->Release(); g_psNebula = nullptr; }
    if (g_psMandelbulb) { g_psMandelbulb->Release(); g_psMandelbulb = nullptr; }
    if (g_psOcean) { g_psOcean->Release(); g_psOcean = nullptr; }
    if (g_psRaymarch) { g_psRaymarch->Release(); g_psRaymarch = nullptr; }
    if (g_psFur) { g_psFur->Release(); g_psFur = nullptr; }
    if (g_psCopy) { g_psCopy->Release(); g_psCopy = nullptr; }
    if (g_ps) { g_ps->Release(); g_ps = nullptr; }
    if (g_vs) { g_vs->Release(); g_vs = nullptr; }
    if (g_samp) { g_samp->Release(); g_samp = nullptr; }
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_swap) { g_swap->Release(); g_swap = nullptr; }
    if (g_context) { g_context->Release(); g_context = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }
}

static HRESULT createRenderTarget() {
    if (!g_swap || !g_device) return E_FAIL;
    ID3D11Texture2D* back = nullptr;
    HRESULT hr = g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back);
    if (FAILED(hr)) return hr;
    hr = g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
    back->Release();
    if (FAILED(hr)) return hr;
    return createDepth3DTarget();
}

static HRESULT createOffscreenTarget() {
    releaseOffscreen();
    if (!g_device || g_renderW == 0 || g_renderH == 0) return E_FAIL;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = g_renderW;
    td.Height = g_renderH;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = g_device->CreateTexture2D(&td, nullptr, &g_offTex);
    if (FAILED(hr)) return hr;
    hr = g_device->CreateRenderTargetView(g_offTex, nullptr, &g_offRtv);
    if (FAILED(hr)) return hr;
    D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = td.Format;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = 1;
    return g_device->CreateShaderResourceView(g_offTex, &sd, &g_offSrv);
}

static void updateRenderSize() {
    UINT bw = std::max<UINT>(1, g_backW);
    UINT bh = std::max<UINT>(1, g_backH);
    // v4.13: 测试期全屏渲染不做 960×540 降采样上限，离屏/3D 视口与输出 backbuffer 1:1。
    double scale = g_fullscreenTest
        ? 1.0
        : std::min(1.0, std::min((double)kMaxRenderW / (double)bw,
                                 (double)kMaxRenderH / (double)bh));
    double ts = (double)g_taskScale;
    if (ts < 0.25) ts = 0.25;
    if (ts > 2.0) ts = 2.0;
    scale *= ts;
    g_renderW = std::max<UINT>(1, (UINT)(bw * scale));
    g_renderH = std::max<UINT>(1, (UINT)(bh * scale));
}

// Rebuild the offscreen target after a per-task render scale change.
static bool applyTaskRenderSize() {
    if (!g_d3dOk || !g_device || !g_context) return false;
    UINT oldW = g_renderW;
    UINT oldH = g_renderH;
    updateRenderSize();
    if (oldW == g_renderW && oldH == g_renderH && g_offTex != nullptr) return false;
    ID3D11RenderTargetView* nullRtv = nullptr;
    g_context->OMSetRenderTargets(1, &nullRtv, 0);
    ID3D11ShaderResourceView* nullSrv = nullptr;
    g_context->PSSetShaderResources(0, 1, &nullSrv);
    HRESULT hr = createOffscreenTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] 重建离屏目标失败 (%ux%u): %s", g_renderW, g_renderH, formatHr(hr).c_str());
        return false;
    }
    logf(L"[d3d] 离屏渲染区切换: %ux%u", g_renderW, g_renderH);
    return true;
}

static bool initD3D(HWND hwnd) {
    g_initAttempted = true;
    RECT rc;
    GetClientRect(hwnd, &rc);
    UINT w = (UINT)std::max<LONG>(1, rc.right - rc.left);
    UINT h = (UINT)std::max<LONG>(1, rc.bottom - rc.top);
    g_backW = w;
    g_backH = h;
    updateRenderSize();

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Width = w;
    sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
    };
    UINT levelCount = ARRAYSIZE(levels);

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels, levelCount, D3D11_SDK_VERSION,
            &sd, &g_swap, &g_device, &g_featureLevel, &g_context);
    g_driverType = L"HARDWARE";
    if (FAILED(hr)) {
        logf(L"[d3d] HARDWARE 创建设备失败: %s，尝试 WARP 软件回退", formatHr(hr).c_str());
        cleanupD3D();
        hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                levels, levelCount, D3D11_SDK_VERSION,
                &sd, &g_swap, &g_device, &g_featureLevel, &g_context);
        g_driverType = L"WARP (software fallback)";
    }
    if (FAILED(hr)) {
        logf(L"[d3d] D3D11 设备创建失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }

    g_renderW = w;
    g_renderH = h;

    IDXGIDevice* dxgiDev = nullptr;
    if (SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDev))) {
        IDXGIAdapter* adapter = nullptr;
        if (SUCCEEDED(dxgiDev->GetAdapter(&adapter)) && adapter) {
            DXGI_ADAPTER_DESC desc = {};
            if (SUCCEEDED(adapter->GetDesc(&desc))) {
                g_adapterDesc = desc.Description;
                logf(L"[d3d] Adapter: %s", desc.Description);
                logf(L"[d3d] VendorId=0x%04X DeviceId=0x%04X SubSysId=0x%08X Revision=0x%04X",
                     desc.VendorId, desc.DeviceId, desc.SubSysId, desc.Revision);
                logf(L"[d3d] DedicatedVideoMemory=%llu MB SharedSystemMemory=%llu MB",
                     (unsigned long long)(desc.DedicatedVideoMemory / (1024ULL * 1024ULL)),
                     (unsigned long long)(desc.SharedSystemMemory / (1024ULL * 1024ULL)));
            }
            adapter->Release();
        }
        dxgiDev->Release();
    }
    if (g_adapterDesc.empty()) g_adapterDesc = L"(未知)";
    updateRenderSize();
    logf(L"[d3d] DriverType=%s FeatureLevel=%s (0x%X) SwapChain=%ux%u fmt=BGRA8 discard 渲染区=%ux%u (上限%ux%u)",
         g_driverType.c_str(), featureLevelName(g_featureLevel), (unsigned)g_featureLevel,
         g_backW, g_backH, g_renderW, g_renderH, kMaxRenderW, kMaxRenderH);

    hr = g_device->CreateVertexShader(g_VSShader, sizeof(g_VSShader), nullptr, &g_vs);
    if (FAILED(hr)) {
        logf(L"[d3d] CreateVertexShader 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSShader, sizeof(g_PSShader), nullptr, &g_ps);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSCopyShader, sizeof(g_PSCopyShader), nullptr, &g_psCopy);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSCopy) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSFurShader, sizeof(g_PSFurShader), nullptr, &g_psFur);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSFur) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSPatternShader, sizeof(g_PSPatternShader), nullptr, &g_psPattern);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSPattern) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSRaymarchShader, sizeof(g_PSRaymarchShader), nullptr, &g_psRaymarch);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSRaymarch) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSOceanShader, sizeof(g_PSOceanShader), nullptr, &g_psOcean);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSOcean) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSMandelbulbShader, sizeof(g_PSMandelbulbShader), nullptr, &g_psMandelbulb);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSMandelbulb) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSNebulaShader, sizeof(g_PSNebulaShader), nullptr, &g_psNebula);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSNebula) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSSpaceShader, sizeof(g_PSSpaceShader), nullptr, &g_psSpace);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSSpace) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreatePixelShader(g_PSCityShader, sizeof(g_PSCityShader), nullptr, &g_psCity);
    if (FAILED(hr)) {
        logf(L"[d3d] CreatePixelShader(PSCity) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = g_device->CreateComputeShader(g_CSProbeShader, sizeof(g_CSProbeShader), nullptr, &g_csProbe);
    if (FAILED(hr)) {
        // 不阻断启动：让“驱动体检”任务把 Compute 不可用记为 FAIL，其余压力任务仍可继续。
        g_csProbe = nullptr;
        logf(L"[d3d] CreateComputeShader(CSProbe) 失败（驱动体检将标记 Compute 不兼容）: %s", formatHr(hr).c_str());
    }

    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.MaxLOD = 0;
    hr = g_device->CreateSamplerState(&sampDesc, &g_samp);
    if (FAILED(hr)) {
        logf(L"[d3d] CreateSamplerState 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(FrameCB);
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    hr = g_device->CreateBuffer(&bd, nullptr, &g_cb);
    if (FAILED(hr)) {
        logf(L"[d3d] CreateBuffer(CB) 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }

    hr = create3DResources();
    if (FAILED(hr)) {
        logf(L"[d3d] 创建 3D 场景资源失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = createRenderTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] CreateRenderTargetView/深度缓冲 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = createOffscreenTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] 创建离屏渲染目标失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }

    logf(L"[d3d] Shader 字节码: VS=%zu PS=%zu PSCopy=%zu PSFur=%zu PSPattern=%zu VS3D=%zu PS3D=%zu CSProbe=%zu bytes",
         sizeof(g_VSShader), sizeof(g_PSShader), sizeof(g_PSCopyShader), sizeof(g_PSFurShader), sizeof(g_PSPatternShader),
         sizeof(g_VS3DShader), sizeof(g_PS3DShader), sizeof(g_CSProbeShader));
    logf(L"[d3d] v4.0 场景 Shader 字节码: Raymarch=%zu Ocean=%zu Mandelbulb=%zu Nebula=%zu Space=%zu City=%zu bytes",
         sizeof(g_PSRaymarchShader), sizeof(g_PSOceanShader), sizeof(g_PSMandelbulbShader),
         sizeof(g_PSNebulaShader), sizeof(g_PSSpaceShader), sizeof(g_PSCityShader));
    g_d3dOk = true;
    return true;
}

static void resizeSwap(UINT w, UINT h) {
    if (!g_d3dOk || !g_swap || !g_context || w == 0 || h == 0) return;
    if (w == g_backW && h == g_backH && g_rtv != nullptr) return;
    g_context->OMSetRenderTargets(0, nullptr, nullptr);
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_context->Flush();
    HRESULT hr = g_swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) {
        logf(L"[d3d] ResizeBuffers(%ux%u) 失败: %s", w, h, formatHr(hr).c_str());
        return;
    }
    g_backW = w;
    g_backH = h;
    updateRenderSize();
    hr = createRenderTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] resize 后创建 RTV 失败: %s", formatHr(hr).c_str());
        return;
    }
    hr = createOffscreenTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] resize 后创建离屏目标失败: %s", formatHr(hr).c_str());
        return;
    }
    g_havePrev = false;
    logf(L"[d3d] ResizeBuffers 完成: 输出=%ux%u 离屏渲染区=%ux%u", g_backW, g_backH, g_renderW, g_renderH);
}

static void layoutControls(int w, int h);

// v4.13: 进入测试全屏模式——D3D 子窗口铺满整个客户区、取消圆角裁剪，swapchain 与离屏
// 目标切到客户区原生像素；仪表盘整窗重绘/局部遥测刷新在测试期间全部跳过。
static void enterFullscreenTestMode() {
    if (!g_main || !g_render) return;
    g_fullscreenTest = true;
    RECT rc;
    GetClientRect(g_main, &rc);
    UINT w = (UINT)std::max<LONG>(1, rc.right - rc.left);
    UINT h = (UINT)std::max<LONG>(1, rc.bottom - rc.top);
    g_renderRect = {0, 0, (LONG)w, (LONG)h};
    g_stageFrameRect = {0, 0, (LONG)w, (LONG)h};
    MoveWindow(g_render, 0, 0, (int)w, (int)h, TRUE);
    SetWindowRgn(g_render, nullptr, TRUE);  // 取消舞台视口的圆角裁剪
    if (g_d3dOk) {
        UINT beforeW = g_backW, beforeH = g_backH;
        resizeSwap(w, h);
        if (beforeW == w && beforeH == h) {
            // 尺寸未触发 ResizeBuffers 时也要按全屏规则重算并重建离屏目标。
            updateRenderSize();
            applyTaskRenderSize();
        }
    }
    logf(L"[fullscreen] 测试画面已铺满整屏: 输出=%ux%u 离屏/3D 渲染区=%ux%u (原生像素，取消 960×540 上限)",
         g_backW, g_backH, g_renderW, g_renderH);
    if (g_d3dOk && ensureHudResources()) {
        resetHudState();
        logf(L"[hud] 全屏帧数 HUD 已启用: 左上角 %dx%d（FPS/帧数/当前任务，每秒刷新，绘制开销不计入帧耗时）",
             g_hudTexW, g_hudTexH);
    } else {
        logLine(L"[warn] [hud] 全屏帧数 HUD 初始化失败，本次测试继续但全屏画面不显示帧数");
    }
}

static void exitFullscreenTestMode(bool allowD3d) {
    if (!g_fullscreenTest) return;
    g_fullscreenTest = false;
    if (!g_main) return;
    RECT rc;
    GetClientRect(g_main, &rc);
    int w = (int)std::max<LONG>(1, rc.right - rc.left);
    int h = (int)std::max<LONG>(1, rc.bottom - rc.top);
    layoutControls(w, h);
    if (allowD3d && g_d3dOk && g_render) {
        int rw = std::max(1, (int)(g_renderRect.right - g_renderRect.left));
        int rh = std::max(1, (int)(g_renderRect.bottom - g_renderRect.top));
        resizeSwap((UINT)rw, (UINT)rh);
    }
    InvalidateRect(g_main, nullptr, FALSE);
    if (g_render) InvalidateRect(g_render, nullptr, FALSE);
}

// ---------------- v3.2 driver compatibility probe ----------------
template <typename T>
static void safeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

static std::wstring formatSupportBits(UINT f) {
    std::wstring s;
    auto add = [&](UINT bit, const wchar_t* name) {
        if (f & bit) {
            if (!s.empty()) s += L"|";
            s += name;
        }
    };
    add(D3D11_FORMAT_SUPPORT_BUFFER, L"BUFFER");
    add(D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER, L"VB");
    add(D3D11_FORMAT_SUPPORT_IA_INDEX_BUFFER, L"IB");
    add(D3D11_FORMAT_SUPPORT_TEXTURE2D, L"TEX2D");
    add(D3D11_FORMAT_SUPPORT_SHADER_LOAD, L"LOAD");
    add(D3D11_FORMAT_SUPPORT_SHADER_SAMPLE, L"SAMPLE");
    add(D3D11_FORMAT_SUPPORT_SHADER_SAMPLE_COMPARISON, L"COMPARE");
    add(D3D11_FORMAT_SUPPORT_MIP, L"MIP");
    add(D3D11_FORMAT_SUPPORT_MIP_AUTOGEN, L"AUTOGEN");
    add(D3D11_FORMAT_SUPPORT_RENDER_TARGET, L"RT");
    add(D3D11_FORMAT_SUPPORT_BLENDABLE, L"BLEND");
    add(D3D11_FORMAT_SUPPORT_DEPTH_STENCIL, L"DS");
    add(D3D11_FORMAT_SUPPORT_CPU_LOCKABLE, L"CPU");
    add(D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE, L"RESOLVE");
    add(D3D11_FORMAT_SUPPORT_DISPLAY, L"DISPLAY");
    add(D3D11_FORMAT_SUPPORT_CAST_WITHIN_BIT_LAYOUT, L"CAST");
    add(D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET, L"MSAA");
    add(D3D11_FORMAT_SUPPORT_MULTISAMPLE_LOAD, L"MSAA_LOAD");
    add(D3D11_FORMAT_SUPPORT_SHADER_GATHER, L"GATHER");
    add(D3D11_FORMAT_SUPPORT_DECODER_OUTPUT, L"DECODER");
    add(D3D11_FORMAT_SUPPORT_VIDEO_PROCESSOR_OUTPUT, L"VPP_OUT");
    add(D3D11_FORMAT_SUPPORT_VIDEO_PROCESSOR_INPUT, L"VPP_IN");
    if (s.empty()) s = L"none";
    return s;
}

static void compatRecord(bool ok, bool required, const std::wstring& detail) {
    const wchar_t* tag = ok ? L"PASS" : (required ? L"FAIL" : L"WARN");
    if (ok) g_compatPass++;
    else if (required) g_compatFail++;
    else g_compatWarn++;
    logf(L"[compat] %s %s", tag, detail.c_str());
}

static HRESULT probeColorTarget(DXGI_FORMAT fmt, UINT sampleCount, bool wantSrv, std::wstring& detail) {
    if (!g_device) return E_FAIL;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = 64;
    td.Height = 64;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = sampleCount;
    td.SampleDesc.Quality = 0;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | (wantSrv ? D3D11_BIND_SHADER_RESOURCE : 0);
    ID3D11Texture2D* tex = nullptr;
    HRESULT hr = g_device->CreateTexture2D(&td, nullptr, &tex);
    if (FAILED(hr)) {
        detail = L"CreateTexture2D " + formatHr(hr);
        return hr;
    }
    ID3D11RenderTargetView* rtv = nullptr;
    hr = g_device->CreateRenderTargetView(tex, nullptr, &rtv);
    if (FAILED(hr)) {
        detail = L"CreateRenderTargetView " + formatHr(hr);
        safeRelease(tex);
        return hr;
    }
    if (wantSrv) {
        D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
        sd.Format = fmt;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MostDetailedMip = 0;
        sd.Texture2D.MipLevels = 1;
        ID3D11ShaderResourceView* srv = nullptr;
        hr = g_device->CreateShaderResourceView(tex, &sd, &srv);
        if (FAILED(hr)) {
            detail = L"CreateShaderResourceView " + formatHr(hr);
            safeRelease(rtv);
            safeRelease(tex);
            return hr;
        }
        safeRelease(srv);
    }
    safeRelease(rtv);
    safeRelease(tex);
    detail = std::wstring(L"CreateTexture2D + RTV") + (wantSrv ? L" + SRV" : L"") + L" OK";
    return S_OK;
}

static HRESULT probeDepthTarget(DXGI_FORMAT fmt, std::wstring& detail) {
    if (!g_device) return E_FAIL;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = 64;
    td.Height = 64;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.SampleDesc.Quality = 0;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ID3D11Texture2D* tex = nullptr;
    HRESULT hr = g_device->CreateTexture2D(&td, nullptr, &tex);
    if (FAILED(hr)) {
        detail = L"CreateTexture2D " + formatHr(hr);
        return hr;
    }
    ID3D11DepthStencilView* dsv = nullptr;
    hr = g_device->CreateDepthStencilView(tex, nullptr, &dsv);
    if (FAILED(hr)) {
        detail = L"CreateDepthStencilView " + formatHr(hr);
        safeRelease(tex);
        return hr;
    }
    safeRelease(dsv);
    safeRelease(tex);
    detail = L"CreateTexture2D + DSV OK";
    return S_OK;
}

static HRESULT probeBcTexture(DXGI_FORMAT fmt, std::wstring& detail) {
    if (!g_device) return E_FAIL;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = 8;
    td.Height = 8;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* tex = nullptr;
    HRESULT hr = g_device->CreateTexture2D(&td, nullptr, &tex);
    if (FAILED(hr)) {
        detail = L"CreateTexture2D " + formatHr(hr);
        return hr;
    }
    safeRelease(tex);
    detail = L"CreateTexture2D(SRV) OK";
    return S_OK;
}

static bool probeMsaa4x(std::wstring& detail) {
    if (!g_device || !g_context) {
        detail = L"device/context unavailable";
        return false;
    }
    UINT quality = 0;
    HRESULT hr = g_device->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &quality);
    if (FAILED(hr) || quality == 0) {
        wchar_t b[96];
        swprintf_s(b, L"CheckMultisampleQualityLevels(4x) hr=%s quality=%u", formatHr(hr).c_str(), quality);
        detail = b;
        return false;
    }
    D3D11_TEXTURE2D_DESC cd = {};
    cd.Width = 64;
    cd.Height = 64;
    cd.MipLevels = 1;
    cd.ArraySize = 1;
    cd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    cd.SampleDesc.Count = 4;
    cd.SampleDesc.Quality = 0;
    cd.Usage = D3D11_USAGE_DEFAULT;
    cd.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D* color = nullptr;
    hr = g_device->CreateTexture2D(&cd, nullptr, &color);
    if (FAILED(hr)) {
        detail = L"Create 4x MSAA color texture " + formatHr(hr);
        return false;
    }
    ID3D11RenderTargetView* rtv = nullptr;
    hr = g_device->CreateRenderTargetView(color, nullptr, &rtv);
    if (FAILED(hr)) {
        detail = L"Create 4x MSAA RTV " + formatHr(hr);
        safeRelease(color);
        return false;
    }
    D3D11_TEXTURE2D_DESC dd = cd;
    dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ID3D11Texture2D* depth = nullptr;
    hr = g_device->CreateTexture2D(&dd, nullptr, &depth);
    if (FAILED(hr)) {
        detail = L"Create 4x MSAA D24S8 texture " + formatHr(hr);
        safeRelease(rtv);
        safeRelease(color);
        return false;
    }
    ID3D11DepthStencilView* dsv = nullptr;
    hr = g_device->CreateDepthStencilView(depth, nullptr, &dsv);
    if (FAILED(hr)) {
        detail = L"Create 4x MSAA DSV " + formatHr(hr);
        safeRelease(depth);
        safeRelease(rtv);
        safeRelease(color);
        return false;
    }
    D3D11_TEXTURE2D_DESC rd = {};
    rd.Width = 64;
    rd.Height = 64;
    rd.MipLevels = 1;
    rd.ArraySize = 1;
    rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rd.SampleDesc.Count = 1;
    rd.Usage = D3D11_USAGE_DEFAULT;
    rd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* resolved = nullptr;
    hr = g_device->CreateTexture2D(&rd, nullptr, &resolved);
    if (FAILED(hr)) {
        detail = L"Create resolve target " + formatHr(hr);
        safeRelease(dsv);
        safeRelease(depth);
        safeRelease(rtv);
        safeRelease(color);
        return false;
    }
    ID3D11RenderTargetView* rtvs[1] = {rtv};
    g_context->OMSetRenderTargets(1, rtvs, dsv);
    const float clearMsaa[4] = {0.1f, 0.2f, 0.3f, 1.0f};
    g_context->ClearRenderTargetView(rtv, clearMsaa);
    g_context->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    g_context->ResolveSubresource(resolved, 0, color, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    ID3D11RenderTargetView* nullRtv = nullptr;
    g_context->OMSetRenderTargets(1, &nullRtv, nullptr);
    safeRelease(resolved);
    safeRelease(dsv);
    safeRelease(depth);
    safeRelease(rtv);
    safeRelease(color);
    detail = L"4x MSAA RGBA8 + D24S8 DSV + ResolveSubresource OK";
    return true;
}

static bool probeComputeUav(std::wstring& detail) {
    if (!g_device || !g_context || !g_csProbe) {
        detail = L"CSProbe shader unavailable";
        return false;
    }
    const UINT count = 256;
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = count * 4;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    bd.CPUAccessFlags = 0;
    bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.StructureByteStride = 4;
    ID3D11Buffer* buf = nullptr;
    HRESULT hr = g_device->CreateBuffer(&bd, nullptr, &buf);
    if (FAILED(hr)) {
        detail = L"CreateBuffer(UAV) " + formatHr(hr);
        return false;
    }
    D3D11_UNORDERED_ACCESS_VIEW_DESC ud = {};
    ud.Format = DXGI_FORMAT_UNKNOWN;
    ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
    ud.Buffer.FirstElement = 0;
    ud.Buffer.NumElements = count;
    ud.Buffer.Flags = 0;
    ID3D11UnorderedAccessView* uav = nullptr;
    hr = g_device->CreateUnorderedAccessView(buf, &ud, &uav);
    if (FAILED(hr)) {
        detail = L"CreateUnorderedAccessView " + formatHr(hr);
        safeRelease(buf);
        return false;
    }
    D3D11_BUFFER_DESC sbd = bd;
    sbd.Usage = D3D11_USAGE_STAGING;
    sbd.BindFlags = 0;
    sbd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Buffer* staging = nullptr;
    hr = g_device->CreateBuffer(&sbd, nullptr, &staging);
    if (FAILED(hr)) {
        detail = L"CreateBuffer(staging) " + formatHr(hr);
        safeRelease(uav);
        safeRelease(buf);
        return false;
    }
    g_context->CSSetShader(g_csProbe, nullptr, 0);
    ID3D11UnorderedAccessView* uavs[1] = {uav};
    g_context->CSSetUnorderedAccessViews(0, 1, uavs, nullptr);
    g_context->Dispatch(4, 1, 1);
    ID3D11UnorderedAccessView* nullUav = nullptr;
    g_context->CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
    g_context->CSSetShader(nullptr, nullptr, 0);
    g_context->CopyResource(staging, buf);
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    hr = g_context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        detail = L"Map staging " + formatHr(hr);
        safeRelease(staging);
        safeRelease(uav);
        safeRelease(buf);
        return false;
    }
    unsigned mismatches = 0;
    const unsigned* vals = (const unsigned*)mapped.pData;
    for (unsigned i = 0; i < count; ++i) {
        unsigned expected = (i * 2654435761u) ^ (i >> 1) ^ 0xA825u;
        if (vals[i] != expected) mismatches++;
    }
    g_context->Unmap(staging, 0);
    safeRelease(staging);
    safeRelease(uav);
    safeRelease(buf);
    wchar_t b[128];
    swprintf_s(b, L"Dispatch(4,1,1) 256 elements, mismatches=%u", mismatches);
    detail = b;
    return mismatches == 0;
}

static void runDriverCompatProbe() {
    g_compatPass = 0;
    g_compatWarn = 0;
    g_compatFail = 0;
    logLine(L"[compat] ===== GPU 驱动适配性体检开始（能力查询 + 运行时探针） =====");
    if (!g_d3dOk || !g_device || !g_context) {
        compatRecord(false, true, L"D3D11 设备不可用，无法进行兼容性体检");
        logLine(L"[compat] ===== 体检中止：设备未初始化 =====");
        return;
    }

    bool featureOk = g_featureLevel >= D3D_FEATURE_LEVEL_11_0;
    compatRecord(featureOk, true,
                 std::wstring(L"D3D11 FeatureLevel≥11_0（SM5.0 管线要求）: ") + featureLevelName(g_featureLevel));
    compatRecord(g_driverType.find(L"WARP") == std::wstring::npos, true,
                 std::wstring(L"硬件驱动路径: ") + g_driverType + L" / 适配器=" + g_adapterDesc);

    IDXGIDevice* dxgiDev = nullptr;
    if (SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDev)) && dxgiDev) {
        IDXGIAdapter* adapter = nullptr;
        if (SUCCEEDED(dxgiDev->GetAdapter(&adapter)) && adapter) {
            DXGI_ADAPTER_DESC desc = {};
            if (SUCCEEDED(adapter->GetDesc(&desc))) {
                logf(L"[compat] INFO DXGI: VendorId=0x%04X DeviceId=0x%04X SubSysId=0x%08X Revision=0x%04X DedicatedVRAM=%llu MB SharedSystem=%llu MB",
                     desc.VendorId, desc.DeviceId, desc.SubSysId, desc.Revision,
                     (unsigned long long)(desc.DedicatedVideoMemory / (1024ULL * 1024ULL)),
                     (unsigned long long)(desc.SharedSystemMemory / (1024ULL * 1024ULL)));
            }
            LARGE_INTEGER umd = {};
            HRESULT uhr = adapter->CheckInterfaceSupport(__uuidof(ID3D11Device), &umd);
            if (SUCCEEDED(uhr)) {
                logf(L"[compat] INFO UMD 驱动版本: %u.%u.%u.%u (raw=0x%08X%08X)",
                     (unsigned)HIWORD(umd.HighPart), (unsigned)LOWORD(umd.HighPart),
                     (unsigned)HIWORD(umd.LowPart), (unsigned)LOWORD(umd.LowPart),
                     (unsigned)umd.HighPart, (unsigned)umd.LowPart);
            } else {
                logf(L"[compat] INFO UMD 版本查询不可用: %s", formatHr(uhr).c_str());
            }
            adapter->Release();
        }
        dxgiDev->Release();
    } else {
        logLine(L"[compat] INFO IDXGIDevice 查询不可用");
    }

    ID3D11Device1* dev1 = nullptr;
    HRESULT d1hr = g_device->QueryInterface(__uuidof(ID3D11Device1), (void**)&dev1);
    logf(L"[compat] INFO 接口层级: ID3D11Device1=%s", (SUCCEEDED(d1hr) && dev1) ? L"支持" : L"不可用");
    safeRelease(dev1);

    D3D11_FEATURE_DATA_THREADING th = {};
    HRESULT fhr = g_device->CheckFeatureSupport(D3D11_FEATURE_THREADING, &th, sizeof(th));
    if (SUCCEEDED(fhr)) {
        logf(L"[compat] INFO 多线程能力: DriverConcurrentCreates=%s DriverCommandLists=%s",
             th.DriverConcurrentCreates ? L"yes" : L"no", th.DriverCommandLists ? L"yes" : L"no");
    } else {
        logf(L"[compat] INFO 多线程能力查询失败: %s", formatHr(fhr).c_str());
    }
    D3D11_FEATURE_DATA_DOUBLES dbl = {};
    fhr = g_device->CheckFeatureSupport(D3D11_FEATURE_DOUBLES, &dbl, sizeof(dbl));
    if (SUCCEEDED(fhr)) {
        logf(L"[compat] INFO double 精度着色器运算: %s", dbl.DoublePrecisionFloatShaderOps ? L"yes" : L"no");
    } else {
        logf(L"[compat] INFO double 精度查询失败: %s", formatHr(fhr).c_str());
    }

    struct FmtDef { DXGI_FORMAT fmt; const wchar_t* name; };
    static const FmtDef kFmts[] = {
        {DXGI_FORMAT_B8G8R8A8_UNORM, L"BGRA8_UNORM"},
        {DXGI_FORMAT_R8G8B8A8_UNORM, L"RGBA8_UNORM"},
        {DXGI_FORMAT_R16G16B16A16_FLOAT, L"RGBA16F"},
        {DXGI_FORMAT_R32G32B32A32_FLOAT, L"RGBA32F"},
        {DXGI_FORMAT_R11G11B10_FLOAT, L"R11G11B10F"},
        {DXGI_FORMAT_R16_FLOAT, L"R16F"},
        {DXGI_FORMAT_R32_FLOAT, L"R32F"},
        {DXGI_FORMAT_R8_UNORM, L"R8_UNORM"},
        {DXGI_FORMAT_D24_UNORM_S8_UINT, L"D24S8"},
        {DXGI_FORMAT_D32_FLOAT, L"D32F"},
        {DXGI_FORMAT_BC1_UNORM, L"BC1_UNORM"},
        {DXGI_FORMAT_BC3_UNORM, L"BC3_UNORM"},
        {DXGI_FORMAT_BC7_UNORM, L"BC7_UNORM"},
    };
    for (int i = 0; i < (int)ARRAYSIZE(kFmts); ++i) {
        UINT sup = 0;
        HRESULT hr = g_device->CheckFormatSupport(kFmts[i].fmt, &sup);
        if (FAILED(hr)) {
            logf(L"[compat] INFO 格式 %s: CheckFormatSupport 失败 %s", kFmts[i].name, formatHr(hr).c_str());
            continue;
        }
        UINT q2 = 0, q4 = 0, q8 = 0;
        g_device->CheckMultisampleQualityLevels(kFmts[i].fmt, 2, &q2);
        g_device->CheckMultisampleQualityLevels(kFmts[i].fmt, 4, &q4);
        g_device->CheckMultisampleQualityLevels(kFmts[i].fmt, 8, &q8);
        logf(L"[compat] INFO 格式 %s: support=0x%X [%s] msaaQ(2/4/8)=%u/%u/%u",
             kFmts[i].name, sup, formatSupportBits(sup).c_str(), q2, q4, q8);
    }

    std::wstring detail;
    HRESULT hr = probeColorTarget(DXGI_FORMAT_B8G8R8A8_UNORM, 1, true, detail);
    compatRecord(SUCCEEDED(hr), true, std::wstring(L"BGRA8 渲染目标（交换链/离屏格式）") + L": " + detail);
    hr = probeColorTarget(DXGI_FORMAT_R8G8B8A8_UNORM, 1, true, detail);
    compatRecord(SUCCEEDED(hr), true, std::wstring(L"RGBA8 渲染目标 + SRV") + L": " + detail);
    hr = probeDepthTarget(DXGI_FORMAT_D24_UNORM_S8_UINT, detail);
    compatRecord(SUCCEEDED(hr), true, std::wstring(L"D24S8 深度模板") + L": " + detail);
    hr = probeColorTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, 1, true, detail);
    compatRecord(SUCCEEDED(hr), false, std::wstring(L"RGBA16F HDR 渲染目标（可选）") + L": " + detail);
    hr = probeDepthTarget(DXGI_FORMAT_D32_FLOAT, detail);
    compatRecord(SUCCEEDED(hr), false, std::wstring(L"D32F 深度（可选）") + L": " + detail);
    hr = probeBcTexture(DXGI_FORMAT_BC1_UNORM, detail);
    compatRecord(SUCCEEDED(hr), false, std::wstring(L"BC1(DXT1) 压缩纹理（可选）") + L": " + detail);
    hr = probeBcTexture(DXGI_FORMAT_BC3_UNORM, detail);
    compatRecord(SUCCEEDED(hr), false, std::wstring(L"BC3(DXT5) 压缩纹理（可选）") + L": " + detail);
    hr = probeBcTexture(DXGI_FORMAT_BC7_UNORM, detail);
    compatRecord(SUCCEEDED(hr), false, std::wstring(L"BC7 压缩纹理（可选）") + L": " + detail);

    std::wstring msaaDetail;
    bool msaaOk = probeMsaa4x(msaaDetail);
    compatRecord(msaaOk, false, std::wstring(L"4x MSAA（RGBA8 + D24S8 + Resolve）可选") + L": " + msaaDetail);

    bool pipesOk = g_vs && g_ps && g_psCopy && g_psFur && g_psPattern && g_vs3d && g_ps3d && g_csProbe &&
                   g_psRaymarch && g_psOcean && g_psMandelbulb && g_psNebula && g_psSpace && g_psCity;
    compatRecord(pipesOk, true, L"着色器阶段创建: 2D/Fur/Pattern/3D/Compute + 6 个第三方移植场景 PS 全部就绪");
    bool res3dOk = g_3dReady && g_vs3d && g_ps3d && g_il3d && g_vb3d && g_ib3d && g_inst3d &&
                   g_cb3d && g_dsv3d && g_rs3d;
    compatRecord(res3dOk, true, L"3D 几何管线资源: 环面 VB/IB/实例缓冲/D24S8 深度/输入布局/光栅状态");

    std::wstring csDetail;
    bool csOk = probeComputeUav(csDetail);
    compatRecord(csOk, true, std::wstring(L"Compute Shader 5.0 + StructuredBuffer UAV 回读") + L": " + csDetail);

    HRESULT removed = g_device->GetDeviceRemovedReason();
    if (FAILED(removed)) {
        logf(L"[compat] ERROR 设备在体检期间报告异常: %s", formatHr(removed).c_str());
    }
    g_context->ClearState();
    logf(L"[compat] ===== 驱动体检结果: PASS=%d WARN=%d FAIL=%d =====", g_compatPass, g_compatWarn, g_compatFail);
    logf(L"[compat] 结论: %s", g_compatFail == 0
         ? L"核心兼容性检查全部通过（WARN 为驱动未提供的可选能力）"
         : L"存在核心兼容性失败（见上方 FAIL 行）");
}

static void resetWindowCounters(double now) {
    g_windowStart = now;
    g_windowFrames = 0;
    g_windowSumMs = 0;
    g_windowMinMs = 1e9;
    g_windowMaxMs = 0;
}

static void resetWindowStats(double now) {
    resetWindowCounters(now);
    g_prevFrameTime = now;
    g_havePrev = true;
}

static void resetStats() {
    g_havePrev = false;
    g_prevFrameTime = 0;
    g_windowStart = 0;
    g_testStart = 0;
    g_frames = 0;
    g_windowFrames = 0;
    g_windowSumMs = 0;
    g_windowMinMs = 1e9;
    g_windowMaxMs = 0;
    g_totalFrames = 0;
    g_totalSumMs = 0;
    g_totalMinMs = 1e9;
    g_totalMaxMs = 0;
    g_statFps = 0;
    g_statAvgMs = 0;
    g_statMaxMs = 0;
    g_statFrames = 0;
    g_fpsHistCount = 0;
    memset(g_fpsHist, 0, sizeof(g_fpsHist));
    g_taskFrames = 0;
    g_taskSumMs = 0;
    g_taskMinMs = 1e9;
    g_taskMaxMs = 0;
    g_testPassed = 0;
    g_testCompleted = false;
    g_testAborted = false;
    g_taskIndex = -1;
    g_taskActive = false;
    g_taskSwitches = 0;
    g_taskScale = 1.0f;
    g_taskClearOnly = false;
    g_taskAltScale = false;
    g_fractalFirst = true;
    g_curKind = TK_CLEAR;
    g_loopIndex = 0;
    g_loopBest = 0.0;
    g_loopWorst = 1e9;
    g_adaptSegment = -1;
    g_adaptInstances = (int)k3dInstances;
    g_adaptBestFps = 0.0;
    g_adaptWorstFps = 1e9;
    g_resGuardLogged = false;
    g_compatPass = 0;
    g_compatWarn = 0;
    g_compatFail = 0;
    g_vramPasses = 0;
    g_vramErrors = 0;
    g_vramSeed = 0;
    memset(g_taskResults, 0, sizeof(g_taskResults));
}

static void finishAllTests(bool aborted, bool deviceLost);
static void beginTask(int idx);
static void paintMainWindowNow();
static void paintLiveStats();

static void startTest() {
    if (g_running) return;
    if (!g_d3dOk) {
        logLine(L"[app] D3D11 未初始化成功，无法开始测试（详见上方错误）");
        updateHeader(L"初始化失败 · 查看运行日志");
        return;
    }
    resetStats();
    g_running = true;
    settleUiAnimationsForRun();
    if (g_showFocus && g_focusButton == BTN_START) g_focusButton = BTN_STOP;
    enterFullscreenTestMode();
    startCpuStressWorkers();
    resetCpuSampler();
    g_testWallStart = nowSec();
    g_testStart = g_testWallStart;
    logLine(L"=== 开始 GPU 压力测试与驱动适配性体检 (v4.16) ===");
    logLine(L"[ui] 测试期全屏渲染：挂起主窗口整窗重绘与局部遥测刷新，任务边界不再绘制仪表盘；3D 画面独占整屏并按原生像素渲染");
    logf(L"[config] 模式=自研 GUI 压力测试 + 第三方 3D 场景移植 (驱动体检/运行时探针 + 真3D环面 + FurMark式烤机 + 3DMark式循环 + OCCT式变载 + 显存校验 + 6 个 AIO 移植场景) 任务数=%d 预计=%d.0s 输出=%ux%u 测试全屏=1 联合压力=%s 同步=Present(0,0)",
         kTestTaskCount, totalTaskSeconds(), g_backW, g_backH, g_jointStress ? L"开" : L"关");
    logLine(L"[task] 计划: 1 驱动体检(2s) → 2 呈现检查(2s) → 3 3D场景(12s) → 4 循环稳定(12s) → 5 自适变载(8s) → 6 显存校验(4s) → 7 缩放切换(3s) → 8 甜甜圈(10s) → 9 持续烤机(10s) → 10 光追极限(8s) → 11 海岸极限(8s) → 12 分形极限(8s) → 13 星云极限(8s) → 14 行星极限(8s) → 15 霓虹极限(8s)");
    logf(L"[task] 全部任务结束后自动停止并输出判定与汇总；可随时点击「停止测试」中止（%.0fs 总时长保护）", kTotalGuardSeconds);
    logLine(L"[thirdparty] 任务 10–15 场景移植自 AIO-Graphics-Test v2.5.1 (Apache-2.0, Copyright 2026 The412Banner)，详见 THIRD_PARTY_NOTICES.md");
    ingestDriverLogs(L"开始测试");
    sampleKgslClock(L"开始测试");
    flushLogFile();
    beginTask(0);
}

static void taskProgress(int& done, int& total, double& frac) {
    total = kTestTaskCount;
    done = 0;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].completed) done++;
    frac = 0.0;
    if (g_running && g_taskActive && g_taskIndex >= 0 && g_taskIndex < kTestTaskCount) {
        double d = kTestTasks[g_taskIndex].duration;
        double e = nowSec() - g_taskStartT;
        if (e < 0) e = 0;
        if (e > d) e = d;
        frac = d > 0.0 ? e / d : 0.0;
    }
}

// v4.3：运行期界面不重绘，任务边界同步刷新时把统计卡对齐到上一项任务的完整结果，
// 保证 FPS / 平均帧耗时 / 最慢帧 / 帧数来自同一采样区间。
static void syncStatsCardToTask(int idx) {
    if (idx < 0 || idx >= kTestTaskCount) return;
    const TaskResultInfo& r = g_taskResults[idx];
    if (!r.touched) return;
    g_statFps = r.avgFps;
    g_statAvgMs = r.avgMs;
    g_statMaxMs = r.maxMs;
    g_statFrames = r.frames;
}

static void beginTask(int idx) {
    if (!g_running) return;
    if (idx >= kTestTaskCount) {
        finishAllTests(false, false);
        return;
    }
    const TestTaskDef& d = kTestTasks[idx];
    g_taskIndex = idx;
    g_taskActive = true;
    g_curKind = (int)d.kind;
    g_taskFrames = 0;
    g_taskSumMs = 0;
    g_taskMinMs = 1e9;
    g_taskMaxMs = 0;
    g_iterations = d.iterations;
    g_taskClearOnly = (d.kind == TK_CLEAR);
    g_taskAltScale = d.alternateScale;
    g_taskAltHigh = true;
    g_taskSwitches = 0;
    g_taskScale = d.alternateScale ? 1.0f : d.renderScale;
    g_loopIndex = 0;
    g_loopCount = 4;
    g_loopStartFrames = 0;
    g_loopBest = 0.0;
    g_loopWorst = 1e9;
    g_adaptSegment = -1;
    g_adaptInstances = (int)k3dInstances;
    g_adaptSegFrames = 0;
    g_adaptBestFps = 0.0;
    g_adaptWorstFps = 1e9;
    g_vramLastPassT = -1.0;
    g_vramSeed = 0;
    g_vramPasses = 0;
    g_vramErrors = 0;
    if (g_d3dOk) applyTaskRenderSize();
    g_hudFpsShown = 0.0;
    g_hudTaskShown = idx;
    g_hudFramesShown = (unsigned long long)g_frames;
    g_hudJointShown = g_jointStress;
    g_hudDirty = true;

    if (d.kind == TK_VRAM) {
        HRESULT vhr = createVramResources();
        if (FAILED(vhr)) {
            logf(L"[error] [vram] 创建 1024×1024 显存校验资源失败: %s", formatHr(vhr).c_str());
        } else {
            logLine(L"[vram] 资源就绪: 1024×1024 RGBA8 渲染目标 + staging 回读缓冲（每 0.5s 一次逐像素校验）");
        }
    }

    wchar_t buf[128];
    swprintf_s(buf, L"运行中 · 任务 %d/%d %s", idx + 1, kTestTaskCount, d.name);
    updateHeader(buf);
    bool direct3D = (d.kind == TK_SCENE3D || d.kind == TK_LOOPS || d.kind == TK_ADAPTIVE);
    bool portedScene = (d.kind == TK_RAYMARCH || d.kind == TK_OCEAN || d.kind == TK_MANDELBULB ||
                        d.kind == TK_NEBULA || d.kind == TK_SPACE || d.kind == TK_CITY);
    if (direct3D) {
        logf(L"[task] (%d/%d) 开始: %s — %s，持续 %.1fs，输出=%ux%u (3D 直绘+深度缓冲)",
             idx + 1, kTestTaskCount, d.name, d.desc, d.duration, g_backW, g_backH);
    } else if (portedScene) {
        logf(L"[task] (%d/%d) 开始: %s — %s，持续 %.1fs，渲染区=%ux%u (第三方 3D 着色器场景，离屏渲染+防频闪拷贝)",
             idx + 1, kTestTaskCount, d.name, d.desc, d.duration, g_renderW, g_renderH);
    } else if (d.kind == TK_CAPS) {
        logf(L"[task] (%d/%d) 开始: %s — %s，持续 %.1fs，输出=%ux%u (能力查询+运行时探针)",
             idx + 1, kTestTaskCount, d.name, d.desc, d.duration, g_backW, g_backH);
    } else if (d.kind == TK_VRAM) {
        logf(L"[task] (%d/%d) 开始: %s — %s，持续 %.1fs，输出=%ux%u (1024×1024 离屏校验)",
             idx + 1, kTestTaskCount, d.name, d.desc, d.duration, g_backW, g_backH);
    } else {
        logf(L"[task] (%d/%d) 开始: %s — %s，持续 %.1fs，渲染区=%ux%u",
             idx + 1, kTestTaskCount, d.name, d.desc, d.duration, g_renderW, g_renderH);
    }
    if (d.kind == TK_CAPS) {
        g_compatPass = 0;
        g_compatWarn = 0;
        g_compatFail = 0;
        runDriverCompatProbe();
    }
    sampleKgslClock(d.name);

    // v4.3：在任务计时开始前同步刷新一次主界面（新任务高亮、上一项芯片结果、
    // 统计卡、日志与状态栏）；绘制耗时只记录到 [ui]，不计入帧间隔与任务时长。
    if (idx > 0) {
        syncStatsCardToTask(idx - 1);
    } else {
        g_statFps = 0.0;
        g_statAvgMs = 0.0;
        g_statMaxMs = 0.0;
        g_statFrames = 0;
    }
    if (!g_fullscreenTest) {
        double uiT0 = nowSec();
        paintMainWindowNow();
        double uiMs = (nowSec() - uiT0) * 1000.0;
        logf(L"[ui] 任务 %d/%d 边界界面刷新=%.0f ms（不计入任务计时与帧耗时）", idx + 1, kTestTaskCount, uiMs);
        if (g_slowUiPaint && !g_slowPaintLogged) {
            g_slowPaintLogged = true;
            logf(L"[ui] 整窗绘制较慢（上次 %.0f ms，阈值 75 ms），空闲微动效自动切换为静态显示", g_lastUiPaintMs);
        }
    }

    double now = nowSec();
    g_taskStartT = now;
    g_taskLastUiTick = now;
    g_taskLastSwitchT = now;
    g_loopStartT = now;
    g_adaptSegStartT = now;
    resetWindowStats(now);
}

static void completeTask(bool aborted) {
    if (!g_taskActive || g_taskIndex < 0 || g_taskIndex >= kTestTaskCount) return;
    const TestTaskDef& d = kTestTasks[g_taskIndex];
    double dur = nowSec() - g_taskStartT;
    if (dur <= 0.0) dur = 0.001;
    TaskResultInfo& r = g_taskResults[g_taskIndex];
    r.touched = true;
    r.completed = !aborted;
    r.kind = (int)d.kind;
    r.seconds = dur;
    r.frames = g_taskFrames;
    r.avgFps = g_taskFrames > 0 ? (double)g_taskFrames / dur : 0.0;
    r.avgMs = g_taskFrames > 0 ? g_taskSumMs / (double)g_taskFrames : 0.0;
    r.maxMs = g_taskMaxMs;
    r.loopsDone = g_loopIndex;
    r.vramPasses = g_vramPasses;
    r.vramErrors = g_vramErrors;
    if (d.kind == TK_ADAPTIVE && g_adaptSegment >= 0 && g_adaptSegment < 8 && g_adaptSegFrames > 0) {
        double sd = nowSec() - g_adaptSegStartT;
        if (sd < 0.05) sd = 0.05;
        double segFps = (double)g_adaptSegFrames / sd;
        if (segFps > g_adaptBestFps) g_adaptBestFps = segFps;
        if (segFps < g_adaptWorstFps) g_adaptWorstFps = segFps;
        logf(L"[adaptive] 段 %d 负载=%d%% 实例=%d 结束: %.2fs 帧数=%llu 平均FPS=%.2f",
             g_adaptSegment + 1, kAdaptLoadPct[g_adaptSegment], g_adaptInstances, sd,
             (unsigned long long)g_adaptSegFrames, segFps);
        g_adaptSegFrames = 0;
    }
    r.adaptBestFps = g_adaptBestFps;
    r.adaptWorstFps = (g_adaptWorstFps > 1e8) ? 0.0 : g_adaptWorstFps;

    bool ok = !aborted && g_taskFrames > 0 && g_d3dOk;
    if (d.kind == TK_CAPS) {
        ok = ok && g_compatFail == 0 && g_compatPass >= 8;
    } else if (d.kind == TK_LOOPS) {
        r.bestLoopFps = g_loopBest;
        r.worstLoopFps = (g_loopWorst > 1e8) ? 0.0 : g_loopWorst;
        r.stability = (g_loopBest > 0.0 && g_loopWorst < 1e8) ? (g_loopWorst / g_loopBest * 100.0) : 0.0;
        ok = ok && g_loopIndex >= g_loopCount && r.stability >= 97.0;
    } else if (d.kind == TK_VRAM) {
        ok = ok && g_vramPasses >= 4 && g_vramErrors == 0;
    }
    r.passed = ok;

    if (d.kind == TK_CAPS) {
        logf(L"[result] %d/%d %s %s: PASS=%d WARN=%d FAIL=%d 时长=%.2fs (核心项 FAIL=0 且 PASS≥8 通过)",
             g_taskIndex + 1, kTestTaskCount, d.name, ok ? L"通过" : (aborted ? L"中止" : L"未通过"),
             g_compatPass, g_compatWarn, g_compatFail, dur);
    } else if (d.kind == TK_LOOPS) {
        logf(L"[result] %d/%d %s %s: 帧率稳定性=%.2f%% (最佳 %.2f FPS / 最差 %.2f FPS，循环 %d/%d，≥97%% 通过线) 时长=%.2fs",
             g_taskIndex + 1, kTestTaskCount, d.name, ok ? L"通过" : (aborted ? L"中止" : L"未通过"),
             r.stability, r.bestLoopFps, r.worstLoopFps, r.loopsDone, g_loopCount, dur);
    } else if (d.kind == TK_VRAM) {
        logf(L"[result] %d/%d %s %s: 校验=%d 次 错误像素=%d 时长=%.2fs",
             g_taskIndex + 1, kTestTaskCount, d.name, ok ? L"通过" : (aborted ? L"中止" : L"未通过"),
             r.vramPasses, r.vramErrors, dur);
    } else if (d.kind == TK_ADAPTIVE) {
        logf(L"[result] %d/%d %s %s: 变载段=%d 最高段FPS=%.2f 最低段FPS=%.2f 时长=%.2fs 帧数=%llu",
             g_taskIndex + 1, kTestTaskCount, d.name, ok ? L"通过" : (aborted ? L"中止" : L"未通过"),
             g_adaptSegment + 1, r.adaptBestFps, r.adaptWorstFps, dur, r.frames);
    } else if (ok) {
        logf(L"[result] %d/%d %s 通过: %.2fs 帧数=%llu 平均FPS=%.2f 平均帧耗时=%.2f ms 最大=%.2f ms",
             g_taskIndex + 1, kTestTaskCount, d.name, dur, r.frames, r.avgFps, r.avgMs, r.maxMs);
    } else {
        logf(L"[result] %d/%d %s %s: %.2fs 帧数=%llu",
             g_taskIndex + 1, kTestTaskCount, d.name, aborted ? L"中止" : L"未通过", dur, r.frames);
    }
    if (ok) g_testPassed++;
    g_taskActive = false;
}

static void finishAllTests(bool aborted, bool deviceLost) {
    if (!g_running) return;
    if (g_taskActive) completeTask(aborted);
    g_taskActive = false;
    g_running = false;
    exitFullscreenTestMode(!deviceLost);
    if (g_showFocus && g_focusButton == BTN_STOP) g_focusButton = BTN_START;
    g_pressedButton = BTN_NONE;
    g_taskScale = 1.0f;
    if (g_d3dOk && !deviceLost) applyTaskRenderSize();

    int done = 0;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].completed) done++;
    g_testCompleted = !aborted && done == kTestTaskCount && g_testPassed == kTestTaskCount;
    g_testAborted = aborted;
    double dur = nowSec() - g_testStart;

    double stability = -1.0, bestLoop = 0.0, worstLoop = 0.0;
    double adaptBest = 0.0, adaptWorst = 0.0;
    bool hasAdapt = false;
    bool hasCompat = false;
    int vramPasses = 0, vramErrors = 0;
    for (int i = 0; i < kTestTaskCount; ++i) {
        if (g_taskResults[i].kind == TK_CAPS && g_taskResults[i].touched) hasCompat = true;
        if (g_taskResults[i].kind == TK_LOOPS && g_taskResults[i].touched) {
            stability = g_taskResults[i].stability;
            bestLoop = g_taskResults[i].bestLoopFps;
            worstLoop = g_taskResults[i].worstLoopFps;
        }
        if (g_taskResults[i].kind == TK_ADAPTIVE && g_taskResults[i].touched) {
            hasAdapt = true;
            adaptBest = g_taskResults[i].adaptBestFps;
            adaptWorst = g_taskResults[i].adaptWorstFps;
        }
        if (g_taskResults[i].kind == TK_VRAM && g_taskResults[i].touched) {
            vramPasses = g_taskResults[i].vramPasses;
            vramErrors = g_taskResults[i].vramErrors;
        }
    }

    if (g_totalFrames > 0 && dur > 0.0) {
        double avg = g_totalSumMs / (double)g_totalFrames;
        double fps = (double)g_totalFrames / dur;
        logf(L"[summary] %s 任务=%d/%d 通过=%d 总时长=%.2fs 渲染帧数=%llu 平均FPS=%.2f 平均帧耗时=%.2f ms 最小=%.2f ms 最大=%.2f ms",
             aborted ? L"手动中止" : L"自动完成", done, kTestTaskCount, g_testPassed, dur,
             (unsigned long long)g_totalFrames, fps, avg,
             g_totalMinMs < 1e8 ? g_totalMinMs : 0.0, g_totalMaxMs);
    } else {
        logf(L"[summary] %s 任务=%d/%d 通过=%d 总时长=%.2fs 渲染帧数=0",
             aborted ? L"手动中止" : L"自动完成", done, kTestTaskCount, g_testPassed, dur);
    }
    if (stability >= 0.0) {
        logf(L"[summary] 帧率稳定性=%.2f%% (最佳循环 %.2f FPS / 最差循环 %.2f FPS，3DMark 式 ≥97%% 为通过)",
             stability, bestLoop, worstLoop);
    }
    if (hasAdapt) {
        logf(L"[summary] 3D 自适变载: 最高段 FPS=%.2f 最低段 FPS=%.2f (OCCT 式变载/瞬态切换)",
             adaptBest, adaptWorst);
    }
    if (vramPasses > 0 || vramErrors > 0) {
        logf(L"[summary] 显存校验: 通过=%d 次 错误像素=%d (逐像素回读比对)",
             vramPasses, vramErrors);
    }
    if (hasCompat) {
        logf(L"[summary] 驱动适配性体检: PASS=%d WARN=%d FAIL=%d (详见 [compat] 行)",
             g_compatPass, g_compatWarn, g_compatFail);
    }
    if (g_testCompleted) {
        logf(L"[verdict] 压力测试通过: %d/%d 项全部通过", g_testPassed, kTestTaskCount);
    } else if (!aborted) {
        logf(L"[verdict] 压力测试未通过: 通过 %d/%d 项，请查看上方 [result]/[error] 明细", g_testPassed, kTestTaskCount);
    } else {
        logf(L"[verdict] 测试中止: 完成 %d/%d 项，通过 %d 项", done, kTestTaskCount, g_testPassed);
    }
    logCpuUsage(L"测试结束");
    stopCpuStressWorkers();
    ingestDriverLogs(L"测试结束");
    logKgslSummary();
    flushLogFile();
    syncStatsCardToTask(g_taskIndex);

    if (aborted) {
        wchar_t buf[96];
        swprintf_s(buf, L"已%s · 完成 %d/%d 项", deviceLost ? L"中止(设备错误)" : L"中止", done, kTestTaskCount);
        updateHeader(buf);
    } else if (g_testCompleted) {
        wchar_t buf[96];
        swprintf_s(buf, L"测试通过 · %d/%d 项", g_testPassed, kTestTaskCount);
        updateHeader(buf);
    } else {
        wchar_t buf[96];
        swprintf_s(buf, L"测试未通过 · 通过 %d/%d 项", g_testPassed, kTestTaskCount);
        updateHeader(buf);
    }
    if (g_render) InvalidateRect(g_render, nullptr, FALSE);
    if (g_main) InvalidateRect(g_main, nullptr, FALSE);
    if (!g_running) kickUiAnimation();
}

static void stopTest() {
    if (!g_running) return;
    finishAllTests(true, false);
}

static void handleDeviceLost(HRESULT hr) {
    logf(L"[error] Present 失败: %s", formatHr(hr).c_str());
    if (g_device) {
        HRESULT reason = g_device->GetDeviceRemovedReason();
        logf(L"[error] GetDeviceRemovedReason=%s", formatHr(reason).c_str());
    }
    if (g_running) finishAllTests(true, true);
    else stopTest();
    g_d3dOk = false;
    updateHeader(L"设备错误/丢失 · 请重启应用");
    if (g_render) InvalidateRect(g_render, nullptr, FALSE);
}

static int verifyVramStaging() {
    if (!g_context || !g_vramStaging) return -1;
    D3D11_MAPPED_SUBRESOURCE map = {};
    HRESULT hr = g_context->Map(g_vramStaging, 0, D3D11_MAP_READ, 0, &map);
    if (FAILED(hr)) {
        logf(L"[error] [vram] staging Map 回读失败: %s", formatHr(hr).c_str());
        return -1;
    }
    unsigned seed = (unsigned)g_vramSeed;
    unsigned long long mismatches = 0;
    for (unsigned y = 0; y < kVramSize; ++y) {
        const unsigned char* row = (const unsigned char*)map.pData + (size_t)y * map.RowPitch;
        for (unsigned x = 0; x < kVramSize; ++x) {
            unsigned v0 = (x * 13u + y * 7u + seed * 17u) & 255u;
            unsigned v1 = (((x ^ y) * 29u) + seed * 5u) & 255u;
            unsigned v2 = (((x * 3u + y * 11u) ^ (seed * 31u))) & 255u;
            const unsigned char* px = row + (size_t)x * 4u;
            if (px[0] != (unsigned char)v0 || px[1] != (unsigned char)v1 ||
                px[2] != (unsigned char)v2 || px[3] != 255u) {
                mismatches++;
            }
        }
    }
    g_context->Unmap(g_vramStaging, 0);
    if (mismatches > 1000000ULL) mismatches = 1000000ULL;
    return (int)mismatches;
}

static void update3DScene(double now) {
    if (!g_3dReady || !g_context || !g_inst3d || !g_cb3d) return;
    float t = (float)(now - g_testStart);
    float aspect = (float)g_backW / (float)std::max<UINT>(1, g_backH);
    float camA = 0.22f * sinf(t * 0.22f);
    float ex = sinf(camA) * 10.8f;
    float ey = 2.8f + 0.7f * sinf(t * 0.35f);
    float ez = -cosf(camA) * 10.8f;
    Mat4 view = matLookAtLH(ex, ey, ez, 0.0f, 0.0f, 0.0f);
    Mat4 proj = matPerspectiveLH(0.8726646f, aspect, 0.1f, 80.0f);
    Mat4 vp = matMul(view, proj);

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (SUCCEEDED(g_context->Map(g_inst3d, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        I3D* inst = (I3D*)mapped.pData;
        static const float pal[8][3] = {
            {0.20f, 0.78f, 1.00f}, {1.00f, 0.38f, 0.72f},
            {1.00f, 0.62f, 0.22f}, {0.40f, 0.95f, 0.55f},
            {0.72f, 0.48f, 1.00f}, {0.20f, 0.95f, 0.88f},
            {1.00f, 0.82f, 0.30f}, {1.00f, 0.45f, 0.38f},
        };
        for (UINT i = 0; i < k3dInstances; ++i) {
            int layer = (int)(i / 16u);
            int slot = (int)(i % 16u);
            float dir = (layer & 1) ? -1.0f : 1.0f;
            float angle = (float)slot * (6.2831853f / 16.0f) + t * (0.30f + 0.07f * layer) * dir + layer * 0.65f;
            float radius = 2.15f + layer * 1.15f;
            float px = cosf(angle) * radius;
            float pz = sinf(angle) * radius;
            float py = sinf(angle * 1.6f + layer * 1.2f) * 1.05f + (layer - 1.5f) * 1.15f;
            float scale = 0.52f + 0.08f * (layer & 1) + 0.05f * sinf(t * 1.8f + i * 0.71f);
            Mat4 w = matMul(matMul(matMul(matScale(scale), matRotX(t * 0.85f + i * 0.37f)),
                                    matRotY(t * 1.15f + i * 0.53f)),
                            matTranslation(px, py, pz));
            memcpy(inst[i].m, w.m, sizeof(w.m));
            const float* c = pal[(layer * 2 + (slot & 1)) & 7];
            inst[i].r = c[0]; inst[i].g = c[1]; inst[i].b = c[2]; inst[i].a = 1.0f;
        }
        g_context->Unmap(g_inst3d, 0);
    }

    if (SUCCEEDED(g_context->Map(g_cb3d, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        Scene3DCB cb = {};
        memcpy(cb.viewProj, vp.m, sizeof(vp.m));
        cb.camPos[0] = ex; cb.camPos[1] = ey; cb.camPos[2] = ez; cb.camPos[3] = 1.0f;
        float lx = -0.35f, ly = 0.78f, lz = -0.52f;
        float ll = sqrtf(lx * lx + ly * ly + lz * lz);
        cb.lightDir[0] = lx / ll; cb.lightDir[1] = ly / ll; cb.lightDir[2] = lz / ll; cb.lightDir[3] = 0.0f;
        cb.params[0] = t; cb.params[1] = aspect; cb.params[2] = 1.0f; cb.params[3] = 0.0f;
        memcpy(mapped.pData, &cb, sizeof(cb));
        g_context->Unmap(g_cb3d, 0);
    }
}

static HRESULT render3DScene(double now, int instanceCount) {
    if (instanceCount < 1) instanceCount = 1;
    if (instanceCount > (int)k3dInstances) instanceCount = (int)k3dInstances;
    update3DScene(now);
    const float bg[4] = {0.015f, 0.022f, 0.038f, 1.0f};
    D3D11_VIEWPORT vp = {0.0f, 0.0f, (float)g_backW, (float)g_backH, 0.0f, 1.0f};
    g_context->RSSetViewports(1, &vp);
    g_context->OMSetRenderTargets(1, &g_rtv, g_dsv3d);
    g_context->ClearRenderTargetView(g_rtv, bg);
    g_context->ClearDepthStencilView(g_dsv3d, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    g_context->IASetInputLayout(g_il3d);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    UINT strides[2] = {sizeof(V3D), sizeof(I3D)};
    UINT offsets[2] = {0, 0};
    ID3D11Buffer* vbs[2] = {g_vb3d, g_inst3d};
    g_context->IASetVertexBuffers(0, 2, vbs, strides, offsets);
    g_context->IASetIndexBuffer(g_ib3d, DXGI_FORMAT_R32_UINT, 0);
    g_context->VSSetShader(g_vs3d, nullptr, 0);
    g_context->PSSetShader(g_ps3d, nullptr, 0);
    g_context->VSSetConstantBuffers(1, 1, &g_cb3d);
    g_context->PSSetConstantBuffers(1, 1, &g_cb3d);
    g_context->RSSetState(g_rs3d);
    if (g_fractalFirst) logf(L"[stage] 首帧: 提交 3D 场景 DrawIndexedInstanced(%u 实例 × %u 三角形)…", (unsigned)instanceCount, g_indexCount3d / 3);
    g_context->DrawIndexedInstanced(g_indexCount3d, (UINT)instanceCount, 0, 0, 0);
    if (g_fractalFirst) logLine(L"[stage] 首帧: 3D 场景 Draw 已提交，调用 Present(0,0)…");
    drawHudOverlay();
    HRESULT hr = g_swap->Present(0, 0);
    // Leave 2D fullscreen tasks with a clean input-assembler / rasterizer state.
    g_context->IASetInputLayout(nullptr);
    ID3D11Buffer* nbuf = nullptr;
    UINT z = 0;
    g_context->IASetVertexBuffers(0, 1, &nbuf, &z, &z);
    g_context->IASetVertexBuffers(1, 1, &nbuf, &z, &z);
    g_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    g_context->VSSetConstantBuffers(1, 1, &nbuf);
    g_context->PSSetConstantBuffers(1, 1, &nbuf);
    g_context->RSSetState(nullptr);
    return hr;
}

static void renderFrame() {
    if (!g_running) return;
    bool baseOk = g_d3dOk && g_device && g_context && g_swap && g_rtv &&
                  g_offRtv && g_offSrv && g_psCopy && g_samp && g_psFur && g_psPattern &&
                  g_psRaymarch && g_psOcean && g_psMandelbulb && g_psNebula && g_psSpace && g_psCity;
    bool res3dOk = g_3dReady && g_vs3d && g_ps3d && g_il3d && g_vb3d && g_ib3d && g_inst3d &&
                   g_cb3d && g_dsv3d && g_rs3d;
    if (!baseOk || !res3dOk) {
        if (!g_resGuardLogged) {
            g_resGuardLogged = true;
            logLine(L"[error] 渲染资源不完整（3D 深度/缓冲或离屏目标丢失，可能 resize 失败），自动中止测试");
        }
        finishAllTests(true, true);
        return;
    }
    if (g_renderW == 0 || g_renderH == 0) return;
    if (!g_taskActive || g_taskIndex < 0 || g_taskIndex >= kTestTaskCount) return;

    const TestTaskDef& cur = kTestTasks[g_taskIndex];
    const float clearColor[4] = {0.04f, 0.05f, 0.08f, 1.0f};

    // Hard safety ceiling: a benchmark run can never be unbounded.
    double now = nowSec();
    if (now - g_testStart > kTotalGuardSeconds) {
        wchar_t guardBuf[96];
        swprintf_s(guardBuf, L"[task] 触发总时长保护 (%.0fs)，自动结束测试", kTotalGuardSeconds);
        logLine(guardBuf);
        finishAllTests(true, false);
        return;
    }

    if (g_havePrev) {
        double ms = (now - g_prevFrameTime) * 1000.0;
        if (g_hudCostMs > 0.0) {
            ms -= g_hudCostMs;
            g_hudCostMs = 0.0;
        }
        if (ms < 0.0) ms = 0.0;
        g_windowFrames++;
        g_frames++;
        g_windowSumMs += ms;
        if (ms < g_windowMinMs) g_windowMinMs = ms;
        if (ms > g_windowMaxMs) g_windowMaxMs = ms;
        g_taskFrames++;
        g_taskSumMs += ms;
        if (ms < g_taskMinMs) g_taskMinMs = ms;
        if (ms > g_taskMaxMs) g_taskMaxMs = ms;
        if (g_curKind == TK_ADAPTIVE) g_adaptSegFrames++;
        if (!g_taskClearOnly) {
            g_totalFrames++;
            g_totalSumMs += ms;
            if (ms < g_totalMinMs) g_totalMinMs = ms;
            if (ms > g_totalMaxMs) g_totalMaxMs = ms;
        }
    }
    g_prevFrameTime = now;
    g_havePrev = true;

    // OCCT-style adaptive 3D load: change the instanced mesh count every second.
    if (g_curKind == TK_ADAPTIVE) {
        int seg = (int)((now - g_taskStartT) / 1.0);
        if (seg < 0) seg = 0;
        if (seg > 7) seg = 7;
        if (seg != g_adaptSegment) {
            if (g_adaptSegment >= 0 && g_adaptSegment < 8) {
                double sd = now - g_adaptSegStartT;
                if (sd < 0.05) sd = 0.05;
                double segFps = (double)g_adaptSegFrames / sd;
                if (segFps > g_adaptBestFps) g_adaptBestFps = segFps;
                if (segFps < g_adaptWorstFps) g_adaptWorstFps = segFps;
                logf(L"[adaptive] 段 %d 负载=%d%% 实例=%d 结束: %.2fs 帧数=%llu 平均FPS=%.2f",
                     g_adaptSegment + 1, kAdaptLoadPct[g_adaptSegment], g_adaptInstances, sd,
                     (unsigned long long)g_adaptSegFrames, segFps);
            }
            g_adaptSegment = seg;
            g_adaptSegStartT = now;
            g_adaptSegFrames = 0;
            int base = cur.iterations > 0 ? cur.iterations : (int)k3dInstances;
            int inst = (int)((double)base * (double)kAdaptLoadPct[seg] / 100.0 + 0.5);
            if (inst < 1) inst = 1;
            if (inst > (int)k3dInstances) inst = (int)k3dInstances;
            g_adaptInstances = inst;
            g_iterations = inst;
            logf(L"[adaptive] 段 %d 负载=%d%% 实例=%d 开始", seg + 1, kAdaptLoadPct[seg], g_adaptInstances);
        }
    }

    HRESULT hr = S_OK;
    double frameStart = nowSec();
    if (g_curKind == TK_CLEAR) {
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_context->ClearRenderTargetView(g_rtv, clearColor);
        drawHudOverlay();
        hr = g_swap->Present(0, 0);
    } else if (g_curKind == TK_CAPS) {
        D3D11_VIEWPORT vpCaps = {0.0f, 0.0f, (float)g_backW, (float)g_backH, 0.0f, 1.0f};
        g_context->RSSetViewports(1, &vpCaps);
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        const float compatBg[4] = {0.025f, 0.055f, 0.07f, 1.0f};
        g_context->ClearRenderTargetView(g_rtv, compatBg);
        drawHudOverlay();
        hr = g_swap->Present(0, 0);
    } else if (g_curKind == TK_SCENE3D || g_curKind == TK_LOOPS || g_curKind == TK_ADAPTIVE) {
        hr = render3DScene(now, g_adaptInstances);
    } else if (g_curKind == TK_VRAM) {
        if (g_vramReady && g_vramTex && g_vramRtv && g_vramSrv && g_vramStaging) {
            double elapsedTask = now - g_taskStartT;
            if (g_vramLastPassT < 0.0 || elapsedTask - g_vramLastPassT >= 0.5) {
                g_vramLastPassT = elapsedTask;
                g_vramSeed++;
                int seed = g_vramSeed;
                FrameCB vc;
                vc.time = (float)elapsedTask;
                vc.iterations = (float)seed;
                vc.resX = (float)kVramSize;
                vc.resY = (float)kVramSize;
                D3D11_MAPPED_SUBRESOURCE mapped = {};
                if (SUCCEEDED(g_context->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                    memcpy(mapped.pData, &vc, sizeof(vc));
                    g_context->Unmap(g_cb, 0);
                }
                D3D11_VIEWPORT vpV = {0.0f, 0.0f, (float)kVramSize, (float)kVramSize, 0.0f, 1.0f};
                g_context->RSSetViewports(1, &vpV);
                g_context->OMSetRenderTargets(1, &g_vramRtv, nullptr);
                g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                g_context->VSSetShader(g_vs, nullptr, 0);
                g_context->PSSetShader(g_psPattern, nullptr, 0);
                g_context->PSSetConstantBuffers(0, 1, &g_cb);
                g_context->Draw(3, 0);
                g_context->CopyResource(g_vramStaging, g_vramTex);
                int mm = verifyVramStaging();
                if (mm == 0) {
                    g_vramPasses++;
                    logf(L"[vram] 校验 #%d seed=%d 通过: 1024×1024 全部像素一致", g_vramPasses, seed);
                } else if (mm < 0) {
                    g_vramErrors++;
                } else {
                    g_vramErrors += mm;
                    logf(L"[error] [vram] 校验 #%d seed=%d 失败: 错误像素=%d", g_vramPasses + 1, seed, mm);
                }
            }
            D3D11_VIEWPORT vpBack = {0.0f, 0.0f, (float)g_backW, (float)g_backH, 0.0f, 1.0f};
            g_context->RSSetViewports(1, &vpBack);
            g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            g_context->VSSetShader(g_vs, nullptr, 0);
            ID3D11ShaderResourceView* vsrv = g_vramSrv;
            g_context->PSSetShaderResources(0, 1, &vsrv);
            g_context->PSSetSamplers(0, 1, &g_samp);
            g_context->PSSetShader(g_psCopy, nullptr, 0);
            g_context->Draw(3, 0);
            ID3D11ShaderResourceView* vnull = nullptr;
            g_context->PSSetShaderResources(0, 1, &vnull);
            drawHudOverlay();
            hr = g_swap->Present(0, 0);
        } else {
            const float errClear[4] = {0.08f, 0.03f, 0.03f, 1.0f};
            g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_context->ClearRenderTargetView(g_rtv, errClear);
            drawHudOverlay();
            hr = g_swap->Present(0, 0);
        }
    } else {
        FrameCB cbData;
        cbData.time = (float)(now - g_testStart);
        bool useFur = (g_curKind == TK_FUR || g_curKind == TK_SUSTAINED);
        ID3D11PixelShader* stagePs = g_ps;
        if (useFur) stagePs = g_psFur;
        else if (g_curKind == TK_RAYMARCH) stagePs = g_psRaymarch;
        else if (g_curKind == TK_OCEAN) stagePs = g_psOcean;
        else if (g_curKind == TK_MANDELBULB) stagePs = g_psMandelbulb;
        else if (g_curKind == TK_NEBULA) stagePs = g_psNebula;
        else if (g_curKind == TK_SPACE) stagePs = g_psSpace;
        else if (g_curKind == TK_CITY) stagePs = g_psCity;
        cbData.iterations = useFur ? 0.0f : (float)g_iterations;
        cbData.resX = (float)g_renderW;
        cbData.resY = (float)g_renderH;

        D3D11_MAPPED_SUBRESOURCE mapped = {};
        if (SUCCEEDED(g_context->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            memcpy(mapped.pData, &cbData, sizeof(cbData));
            g_context->Unmap(g_cb, 0);
        }

        D3D11_VIEWPORT vpOff = {};
        vpOff.TopLeftX = 0;
        vpOff.TopLeftY = 0;
        vpOff.Width = (float)g_renderW;
        vpOff.Height = (float)g_renderH;
        vpOff.MinDepth = 0.0f;
        vpOff.MaxDepth = 1.0f;
        g_context->RSSetViewports(1, &vpOff);
        g_context->OMSetRenderTargets(1, &g_offRtv, nullptr);

        g_context->ClearRenderTargetView(g_offRtv, clearColor);
        g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_context->VSSetShader(g_vs, nullptr, 0);
        g_context->PSSetShader(stagePs, nullptr, 0);
        g_context->PSSetConstantBuffers(0, 1, &g_cb);
        if (g_fractalFirst) logLine(L"[stage] 首帧: 提交离屏场景 Draw(3)…");
        g_context->Draw(3, 0);

        D3D11_VIEWPORT vpBack = {};
        vpBack.TopLeftX = 0;
        vpBack.TopLeftY = 0;
        vpBack.Width = (float)g_backW;
        vpBack.Height = (float)g_backH;
        vpBack.MinDepth = 0.0f;
        vpBack.MaxDepth = 1.0f;
        g_context->RSSetViewports(1, &vpBack);
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        ID3D11ShaderResourceView* srv = g_offSrv;
        g_context->PSSetShaderResources(0, 1, &srv);
        g_context->PSSetSamplers(0, 1, &g_samp);
        g_context->PSSetShader(g_psCopy, nullptr, 0);
        g_context->Draw(3, 0);
        ID3D11ShaderResourceView* nullSrv = nullptr;
        g_context->PSSetShaderResources(0, 1, &nullSrv);
        if (g_fractalFirst) logLine(L"[stage] 首帧: 离屏 Draw 与全屏拷贝已提交，调用 Present(0,0)…");

        drawHudOverlay();
        hr = g_swap->Present(0, 0);
    }

    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        handleDeviceLost(hr);
        return;
    }
    if (FAILED(hr)) {
        logf(L"[error] Present 失败: %s", formatHr(hr).c_str());
        finishAllTests(true, false);
        return;
    }

    double after = nowSec();
    if (g_fractalFirst && g_curKind != TK_CLEAR && g_curKind != TK_CAPS && g_curKind != TK_VRAM) {
        logf(L"[stage] 首帧完成: Present=%s 首帧耗时=%.2f ms (含首次管线编译)",
             formatHr(hr).c_str(), (after - frameStart) * 1000.0);
        g_fractalFirst = false;
        g_prevFrameTime = after;
    }

    // Offscreen scale switching (50% <-> 100%).
    if (g_taskAltScale && (after - g_taskLastSwitchT) >= 1.0) {
        g_taskAltHigh = !g_taskAltHigh;
        g_taskScale = g_taskAltHigh ? 1.0f : 0.5f;
        g_taskLastSwitchT = after;
        g_taskSwitches++;
        applyTaskRenderSize();
        logf(L"[task] 缩放切换 #%d: 渲染区=%ux%u → 输出=%ux%u (PSCopy 拉伸)",
             g_taskSwitches, g_renderW, g_renderH, g_backW, g_backH);
        resetWindowStats(after);
        // v4.3：缩放切换仅写日志，不触发主窗口重绘（运行期界面在任务边界统一刷新）。
    }

    // 3DMark-style loops: close each loop and record its average FPS.
    if (g_curKind == TK_LOOPS) {
        double loopDur = cur.duration / (double)g_loopCount;
        while (g_loopIndex < g_loopCount && (after - g_taskStartT) >= loopDur * (double)(g_loopIndex + 1)) {
            double lt = after - g_loopStartT;
            if (lt < 0.05) lt = 0.05;
            unsigned long long lf = g_taskFrames - g_loopStartFrames;
            double lfps = (double)lf / lt;
            if (lfps > g_loopBest) g_loopBest = lfps;
            if (lfps < g_loopWorst) g_loopWorst = lfps;
            logf(L"[loop] 第 %d/%d 轮: %.2fs 帧数=%llu 平均FPS=%.2f",
                 g_loopIndex + 1, g_loopCount, lt, lf, lfps);
            g_loopStartT = after;
            g_loopStartFrames = g_taskFrames;
            g_loopIndex++;
        }
    }

    if (after - g_taskStartT >= cur.duration) {
        int finished = g_taskIndex;
        completeTask(false);
        if (finished + 1 >= kTestTaskCount) finishAllTests(false, false);
        else beginTask(finished + 1);
        return;
    }

    if (g_windowFrames > 0 && (after - g_windowStart) >= 1.0) {
        double winSec = after - g_windowStart;
        double fps = (double)g_windowFrames / winSec;
        double avg = g_windowSumMs / (double)g_windowFrames;
        wchar_t modeInfo[48];
        if (g_curKind == TK_CAPS) {
            swprintf_s(modeInfo, L"mode=compat pass=%d fail=%d", g_compatPass, g_compatFail);
        } else if (g_curKind == TK_SCENE3D || g_curKind == TK_LOOPS || g_curKind == TK_ADAPTIVE) {
            swprintf_s(modeInfo, L"mode=3D inst=%d", g_adaptInstances);
        } else {
            swprintf_s(modeInfo, L"iter=%d", g_iterations);
        }
        logf(L"[stat] t=%.1fs task=%d/%d fps=%.1f avg=%.2fms min=%.2fms max=%.2fms frames=%llu %s res=%ux%u out=%ux%u",
             after - g_testStart, g_taskIndex + 1, kTestTaskCount, fps, avg,
             g_windowMinMs, g_windowMaxMs, (unsigned long long)g_windowFrames,
             modeInfo, g_renderW, g_renderH, g_backW, g_backH);
        logCpuUsage(L"测试中");
        g_statFps = fps;
        g_statAvgMs = avg;
        g_statMaxMs = g_windowMaxMs;
        g_statFrames = g_windowFrames;
        g_hudFpsShown = fps;
        g_hudFramesShown = (unsigned long long)g_frames;
        g_hudTaskShown = g_taskIndex;
        g_hudJointShown = g_jointStress;
        g_hudDirty = true;
        if (g_fpsHistCount < kFpsHistMax) {
            g_fpsHist[g_fpsHistCount++] = (float)fps;
        } else {
            memmove(g_fpsHist, g_fpsHist + 1, sizeof(float) * (kFpsHistMax - 1));
            g_fpsHist[kFpsHistMax - 1] = (float)fps;
        }
        // v4.6：实时显示每秒统计——只把性能卡的 4 个数值矩形用 GDI 局部重绘到窗口 DC，
        // 不 InvalidateRect、不触发整窗绘制，保持 v4.3 测量期重绘隔离与帧节奏。
        paintLiveStats();
        resetWindowCounters(after);
    }
}

// ---------------- UI painting ----------------
static void recreateFonts() {
    auto make = [](int px, int weight, const wchar_t* face) -> HFONT {
        return CreateFontW(-std::max(1, px), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    };
    if (g_fontTitle) DeleteObject(g_fontTitle);
    if (g_fontSubtitle) DeleteObject(g_fontSubtitle);
    if (g_fontCardTitle) DeleteObject(g_fontCardTitle);
    if (g_fontStatLabel) DeleteObject(g_fontStatLabel);
    if (g_fontStatValue) DeleteObject(g_fontStatValue);
    if (g_fontButton) DeleteObject(g_fontButton);
    if (g_fontSmall) DeleteObject(g_fontSmall);
    if (g_fontMono) DeleteObject(g_fontMono);
    if (g_fontIdleTitle) DeleteObject(g_fontIdleTitle);
    if (g_fontMetric) DeleteObject(g_fontMetric);
    if (g_fontMetricSmall) DeleteObject(g_fontMetricSmall);
    if (g_fontTaskName) DeleteObject(g_fontTaskName);
    if (g_fontMicroUI) DeleteObject(g_fontMicroUI);
    if (g_fontMicroMono) DeleteObject(g_fontMicroMono);
    g_fontTitle = make(S(22), 600, L"Microsoft YaHei UI");
    g_fontSubtitle = make(S(11), 400, L"Microsoft YaHei UI");
    g_fontCardTitle = make(S(12), 600, L"Microsoft YaHei UI");
    g_fontStatLabel = make(S(11), 400, L"Microsoft YaHei UI");
    // Monospace bold values keep digits tabular, so live FPS / ms readings do not jitter.
    g_fontStatValue = make(S(24), 700, L"Consolas");
    g_fontButton = make(S(13), 600, L"Microsoft YaHei UI");
    g_fontSmall = make(S(12), 400, L"Microsoft YaHei UI");
    g_fontMono = make(S(12), 400, L"Consolas");
    g_fontIdleTitle = make(S(20), 600, L"Microsoft YaHei UI");
    // v4.9: readout table uses 24px for the primary FPS row and 17px for secondary rows.
    g_fontMetric = make(S(17), 700, L"Consolas");
    g_fontMetricSmall = make(S(12), 700, L"Consolas");
    g_fontTaskName = make(S(12), 500, L"Microsoft YaHei UI");
    // v4.10: compact secondary line inside the phase-lane task sequence.
    g_fontMicroUI = make(S(10), 600, L"Microsoft YaHei UI");
    g_fontMicroMono = make(S(10), 600, L"Consolas");
}

static void initGdiplus() {
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &input, nullptr);
}

static void makeRoundPath(Gdiplus::GraphicsPath& path, const RECT& r, int radius) {
    float x = (float)r.left + 0.5f;
    float y = (float)r.top + 0.5f;
    float w = (float)(r.right - r.left) - 1.0f;
    float h = (float)(r.bottom - r.top) - 1.0f;
    if (w <= 0.0f || h <= 0.0f) {
        path.AddRectangle(Gdiplus::RectF(x, y, std::max(1.0f, w), std::max(1.0f, h)));
        return;
    }
    float rad = (float)std::min(radius, (int)(std::min(w, h) / 2.0f));
    if (rad < 0.5f) {
        path.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    float d = rad * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

// v4.5: at high DPI (PocketNT 250%) rounded shapes use GDI RoundRect; GDI+ anti-aliased
// paths there cost hundreds of ms per full repaint on this device. Normal DPI keeps GDI+.
static bool gdiRoundFastPath() {
    return g_scale >= 2.0f;
}

// Antialiased rounded rectangle through GDI+; GDI RoundRect is aliased at 1x scale.
static void fillRound(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (gdiRoundFastPath()) {
        HBRUSH br = CreateSolidBrush(fill);
        HGDIOBJ oldB = SelectObject(dc, br);
        HGDIOBJ oldP = nullptr;
        HPEN pen = nullptr;
        if (border != fill) {
            pen = CreatePen(PS_SOLID, 1, border);
            oldP = SelectObject(dc, pen);
        } else {
            oldP = SelectObject(dc, GetStockObject(NULL_PEN));
        }
        int d = std::max(1, radius * 2);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, d, d);
        SelectObject(dc, oldP);
        SelectObject(dc, oldB);
        if (pen) DeleteObject(pen);
        DeleteObject(br);
        return;
    }
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath path;
    makeRoundPath(path, r, radius);
    Gdiplus::SolidBrush br(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillPath(&br, &path);
    if (border != fill) {
        Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), 1.0f);
        g.DrawPath(&pen, &path);
    }
}

static COLORREF mixColor(COLORREF a, COLORREF b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    int r = (int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t + 0.5f);
    int g = (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t + 0.5f);
    int bl = (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t + 0.5f);
    return RGB(std::max(0, std::min(255, r)), std::max(0, std::min(255, g)), std::max(0, std::min(255, bl)));
}

static float easeOutCubic(float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

static float easeOutQuart(float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    float u = 1.0f - t;
    return 1.0f - u * u * u * u;
}

static float easeInCubic(float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    return t * t * t;
}

static void fillRoundAlpha(HDC dc, const RECT& r, int radius, COLORREF fill, int fillAlpha,
                           COLORREF border, int borderAlpha) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath path;
    makeRoundPath(path, r, radius);
    if (fillAlpha > 0) {
        Gdiplus::SolidBrush br(Gdiplus::Color((BYTE)std::max(0, std::min(255, fillAlpha)),
                                              GetRValue(fill), GetGValue(fill), GetBValue(fill)));
        g.FillPath(&br, &path);
    }
    if (borderAlpha > 0) {
        Gdiplus::Pen pen(Gdiplus::Color((BYTE)std::max(0, std::min(255, borderAlpha)),
                                        GetRValue(border), GetGValue(border), GetBValue(border)), 1.0f);
        g.DrawPath(&pen, &path);
    }
}

static void strokeRound(HDC dc, const RECT& r, int radius, COLORREF color, float width) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (gdiRoundFastPath()) {
        int pw = std::max(1, (int)(width + 0.5f));
        HPEN pen = CreatePen(PS_SOLID, pw, color);
        HGDIOBJ oldP = SelectObject(dc, pen);
        HGDIOBJ oldB = SelectObject(dc, GetStockObject(NULL_BRUSH));
        int d = std::max(1, radius * 2);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, d, d);
        SelectObject(dc, oldB);
        SelectObject(dc, oldP);
        DeleteObject(pen);
        return;
    }
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath path;
    makeRoundPath(path, r, radius);
    Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color)), width);
    g.DrawPath(&pen, &path);
}

static void fillHairline(HDC dc, int x1, int y1, int x2, int y2, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    RECT r = {x1, y1, x2, y2};
    FillRect(dc, &r, br);
    DeleteObject(br);
}

static void drawTextIn(HDC dc, const std::wstring& text, const RECT& r, COLORREF color, HFONT font, UINT fmt) {
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT tr = r;
    DrawTextW(dc, text.c_str(), (int)text.size(), &tr, fmt | DT_NOPREFIX);
    SelectObject(dc, old);
}

static bool isButtonEnabled(int id) {
    switch (id) {
        case BTN_START: return g_d3dOk && !g_running;
        case BTN_STOP: return g_running;
        case BTN_COPY: return !g_allLog.empty();
        case BTN_OPEN: return !g_logDir.empty();
        default: return false;
    }
}

static int hitButton(int x, int y) {
    POINT pt = {x, y};
    // v4.9: Start and Stop share one transport slot; only the enabled one answers hit tests.
    if (isButtonEnabled(BTN_START) && PtInRect(&g_rectStart, pt)) return BTN_START;
    if (isButtonEnabled(BTN_STOP) && PtInRect(&g_rectStop, pt)) return BTN_STOP;
    if (PtInRect(&g_rectCopy, pt)) return BTN_COPY;
    if (PtInRect(&g_rectOpen, pt)) return BTN_OPEN;
    return BTN_NONE;
}

static int buttonSlot(int id) {
    return (id >= BTN_START && id <= BTN_OPEN) ? id : 0;
}

static float buttonHotTarget(int id) {
    return (isButtonEnabled(id) && g_hotButton == id) ? 1.0f : 0.0f;
}

static float buttonPressTarget(int id) {
    return (isButtonEnabled(id) && g_pressedButton == id && g_hotButton == id) ? 1.0f : 0.0f;
}

static void snapButtonAnimations() {
    for (int id = BTN_START; id <= BTN_OPEN; ++id) {
        g_btnHotAnim[id] = buttonHotTarget(id);
        g_btnPressAnim[id] = buttonPressTarget(id);
        g_btnRipple[id].active = false;
    }
}

static bool windowIsForeground() {
    return g_main && GetForegroundWindow() == g_main;
}

// FeelCurve moving-border-button trigger: primary action only, while enabled and hot/pressed/focused.
static bool movingBorderActive() {
    if (!isButtonEnabled(BTN_START)) return false;
    return g_hotButton == BTN_START || g_pressedButton == BTN_START ||
           (g_showFocus && g_focusButton == BTN_START);
}

static float copyConfirmMix(ULONGLONG now) {
    if (!g_copyOkStartMs || now < g_copyOkStartMs) return 0.0f;
    ULONGLONG el = now - g_copyOkStartMs;
    ULONGLONG m = (ULONGLONG)kCopyMorphMs;
    ULONGLONG h = (ULONGLONG)kCopyHoldMs;
    if (el < m) return easeOutCubic((float)el / (float)m);
    if (el < m + h) return 1.0f;
    if (el < m + h + m) return 1.0f - easeOutCubic((float)(el - m - h) / (float)m);
    return 0.0f;
}

// Starts the lightweight UI easing timer only when something actually moves. During a
// benchmark run (g_running), with reduced motion, or when idle full-window paints are slow,
// states snap instantly so the UI thread never competes with the render loop or lags behind.
static void kickUiAnimation() {
    if (!g_main) return;
    if (!uiMotionAllowed()) {
        snapButtonAnimations();
        g_borderRunning = false;
        if (g_uiAnimTimerOn) {
            KillTimer(g_main, 2);
            g_uiAnimTimerOn = false;
        }
        if (!g_toastText.empty()) {
            ULONGLONG now = GetTickCount64();
            if (now < g_toastUntil) {
                SetTimer(g_main, 1, (UINT)std::max<ULONGLONG>(1, g_toastUntil - now), nullptr);
            } else {
                g_toastText.clear();
            }
        }
        if (g_copyOkStartMs) {
            ULONGLONG now = GetTickCount64();
            ULONGLONG total = (ULONGLONG)kCopyMorphMs * 2 + kCopyHoldMs;
            ULONGLONG el = (now > g_copyOkStartMs) ? (now - g_copyOkStartMs) : 0;
            if (el >= total) {
                g_copyOkStartMs = 0;
                g_copyStaticHold = false;
                KillTimer(g_main, 3);
            } else if (!g_copyStaticHold) {
                g_copyStaticHold = true;
                SetTimer(g_main, 3, (UINT)std::max<ULONGLONG>(1, total - el), nullptr);
            }
        }
        if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    if (g_copyOkStartMs && g_copyStaticHold) {
        // Motion became available again: hand the confirmation back to the animated morph path.
        g_copyStaticHold = false;
        KillTimer(g_main, 3);
    }
    if (!g_uiAnimTimerOn) {
        g_uiAnimLastTick = GetTickCount64();
        if (SetTimer(g_main, 2, 15, nullptr)) g_uiAnimTimerOn = true;
    }
}

static void settleUiAnimationsForRun() {
    snapButtonAnimations();
    g_borderRunning = false;
    if (!g_main) return;
    if (g_uiAnimTimerOn) {
        KillTimer(g_main, 2);
        g_uiAnimTimerOn = false;
    }
    if (g_copyOkStartMs || g_copyStaticHold) {
        KillTimer(g_main, 3);
        g_copyOkStartMs = 0;
        g_copyStaticHold = false;
    }
    if (!g_toastText.empty()) {
        ULONGLONG now = GetTickCount64();
        if (now < g_toastUntil) {
            SetTimer(g_main, 1, (UINT)std::max<ULONGLONG>(1, g_toastUntil - now), nullptr);
        } else {
            g_toastText.clear();
        }
    }
    // v4.3：运行开始后的首帧由 beginTask 边界同步绘制，这里不再另发整窗失效。
    if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
}

static void startCopyConfirmation() {
    if (!g_main || g_running) return;
    g_copyOkStartMs = GetTickCount64();
    if (uiMotionAllowed()) {
        g_copyStaticHold = false;
        KillTimer(g_main, 3);
        kickUiAnimation();
    } else {
        // Reduced motion / slow paint: show the static check for holdMs, then restore once.
        g_copyStaticHold = true;
        SetTimer(g_main, 3, (UINT)kCopyHoldMs, nullptr);
    }
}

static void uiAnimTick() {
    if (!uiMotionAllowed()) {
        kickUiAnimation();
        return;
    }
    ULONGLONG now = GetTickCount64();
    float dt = (float)(now - g_uiAnimLastTick) / 1000.0f;
    if (dt <= 0.0005f) dt = 0.015f;
    if (dt > 0.05f) dt = 0.05f;
    g_uiAnimLastTick = now;
    bool animating = false;
    const float kh = 1.0f - (float)std::exp(-dt / 0.11f);
    const float kp = 1.0f - (float)std::exp(-dt / 0.055f);
    for (int id = BTN_START; id <= BTN_OPEN; ++id) {
        float th = buttonHotTarget(id);
        float tp = buttonPressTarget(id);
        g_btnHotAnim[id] += (th - g_btnHotAnim[id]) * kh;
        g_btnPressAnim[id] += (tp - g_btnPressAnim[id]) * kp;
        if (std::fabs(th - g_btnHotAnim[id]) < 0.004f) g_btnHotAnim[id] = th; else animating = true;
        if (std::fabs(tp - g_btnPressAnim[id]) < 0.004f) g_btnPressAnim[id] = tp; else animating = true;
        ButtonRipple& rp = g_btnRipple[id];
        if (rp.active) {
            if (now - rp.startMs >= (ULONGLONG)kRippleMs) rp.active = false;
            else animating = true;
        }
    }
    if (g_copyOkStartMs) {
        ULONGLONG total = (ULONGLONG)kCopyMorphMs * 2 + kCopyHoldMs;
        if (now - g_copyOkStartMs >= total) {
            g_copyOkStartMs = 0;
            g_copyStaticHold = false;
            KillTimer(g_main, 3);
        } else {
            animating = true;
        }
    }
    // FeelCurve moving-border-button: pause in background, resume from the paused angle.
    if (movingBorderActive() && windowIsForeground()) {
        if (!g_borderRunning) {
            g_borderRunning = true;
            g_borderLastMs = now;
        } else {
            float dtS = (float)(now - g_borderLastMs) / 1000.0f;
            g_borderLastMs = now;
            if (dtS < 0.0f) dtS = 0.0f;
            if (dtS > 0.10f) dtS = 0.10f;
            g_borderPhase = std::fmod(g_borderPhase + dtS / kBorderPeriodSec, 1.0f);
            if (g_borderPhase < 0.0f) g_borderPhase += 1.0f;
        }
        animating = true;
    } else {
        g_borderRunning = false;
    }
    if (!g_toastText.empty()) {
        ULONGLONG endAll = g_toastUntil + (ULONGLONG)kToastExitMs + 30;
        if (now < endAll) animating = true;
        else g_toastText.clear();
    }
    if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
    if (!animating) {
        KillTimer(g_main, 2);
        g_uiAnimTimerOn = false;
    }
}

// ---- v4.4 FeelCurve drawing helpers -------------------------------------------------------

static Gdiplus::PointF roundRectPoint(const Gdiplus::RectF& r, float rad, float dist) {
    const float kPi = 3.14159265358979323846f;
    float w = r.Width;
    float h = r.Height;
    rad = std::max(0.0f, std::min(rad, std::min(w, h) * 0.5f));
    float sw = std::max(0.0f, w - 2.0f * rad);
    float sh = std::max(0.0f, h - 2.0f * rad);
    float arc = kPi * 0.5f * rad;
    float per = 2.0f * sw + 2.0f * sh + 4.0f * arc;
    if (per <= 0.0001f) return Gdiplus::PointF(r.X + w * 0.5f, r.Y + h * 0.5f);
    dist = std::fmod(dist, per);
    if (dist < 0.0f) dist += per;
    const float x = r.X;
    const float y = r.Y;
    auto arcPoint = [&](float cx, float cy, float a0, float d) {
        float a = a0 + (rad > 0.0001f ? d / rad : 0.0f);
        return Gdiplus::PointF(cx + rad * std::cos(a), cy + rad * std::sin(a));
    };
    if (dist <= sw) return Gdiplus::PointF(x + rad + dist, y);
    dist -= sw;
    if (dist <= arc) return arcPoint(x + w - rad, y + rad, -kPi * 0.5f, dist);
    dist -= arc;
    if (dist <= sh) return Gdiplus::PointF(x + w, y + rad + dist);
    dist -= sh;
    if (dist <= arc) return arcPoint(x + w - rad, y + h - rad, 0.0f, dist);
    dist -= arc;
    if (dist <= sw) return Gdiplus::PointF(x + w - rad - dist, y + h);
    dist -= sw;
    if (dist <= arc) return arcPoint(x + rad, y + h - rad, kPi * 0.5f, dist);
    dist -= arc;
    if (dist <= sh) return Gdiplus::PointF(x, y + h - rad - dist);
    dist -= sh;
    if (dist <= arc) return arcPoint(x + rad, y + rad, kPi, dist);
    return Gdiplus::PointF(x + rad, y);
}

// FeelCurve moving-border-button: a conic-like beam runs around the border (period 3 s,
// thickness 3, corner 12), drawn inside the button outline so the center panel stays solid.
static void drawMovingBorder(HDC dc, const RECT& r, int corner) {
    if (!movingBorderActive()) return;
    float thick = std::max(1.0f, (float)S(kBorderThicknessPx));
    float inset = thick * 0.5f;
    float w = (float)(r.right - r.left) - 2.0f * inset;
    float h = (float)(r.bottom - r.top) - 2.0f * inset;
    if (w <= 4.0f || h <= 4.0f) return;
    Gdiplus::RectF rr((float)r.left + inset, (float)r.top + inset, w, h);
    float rad = std::max(1.0f, std::min((float)corner - inset, std::min(w, h) * 0.5f));
    float sw = std::max(0.0f, w - 2.0f * rad);
    float sh = std::max(0.0f, h - 2.0f * rad);
    float arc = 3.14159265f * 0.5f * rad;
    float per = 2.0f * sw + 2.0f * sh + 4.0f * arc;
    if (per <= 1.0f) return;
    float phase = 0.14f;
    if (uiMotionAllowed()) {
        phase = g_borderPhase;
        if (phase < 0.0f || phase >= 1.0f) phase = 0.0f;
    }
    float head = phase * per;
    float tailLen = per * 0.30f;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const int kSeg = 20;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < kSeg; ++i) {
            float t0 = (float)i / (float)kSeg;
            float t1 = (float)(i + 1) / (float)kSeg;
            Gdiplus::PointF p0 = roundRectPoint(rr, rad, head - tailLen + tailLen * t0);
            Gdiplus::PointF p1 = roundRectPoint(rr, rad, head - tailLen + tailLen * t1);
            float k = std::pow(t1, 1.7f);
            int cr = 255;
            int cg = 194 + (int)(42.0f * k);
            int cb = 126 + (int)(68.0f * k);
            if (pass == 0) {
                Gdiplus::Pen glow(Gdiplus::Color((BYTE)std::min(255, (int)(34.0f * k)), cr, cg, cb),
                                  thick * 2.4f);
                glow.SetStartCap(Gdiplus::LineCapRound);
                glow.SetEndCap(Gdiplus::LineCapRound);
                g.DrawLine(&glow, p0, p1);
            } else {
                Gdiplus::Pen pen(Gdiplus::Color((BYTE)std::min(255, (int)(246.0f * k)), cr, cg, cb),
                                 thick);
                pen.SetStartCap(Gdiplus::LineCapRound);
                pen.SetEndCap(Gdiplus::LineCapRound);
                g.DrawLine(&pen, p0, p1);
            }
        }
    }
}

// FeelCurve click-ripple: circle expands from the pointer/press origin (220 logical px in
// 320 ms) and is clipped to the rounded button; keyboard activation starts from the center.
static void drawButtonRipple(HDC dc, const RECT& r, int id, bool primary, bool danger, int corner) {
    if (!uiMotionAllowed()) return;
    ButtonRipple& rp = g_btnRipple[id];
    if (!rp.active) return;
    ULONGLONG now = GetTickCount64();
    ULONGLONG el = now - rp.startMs;
    if (el >= (ULONGLONG)kRippleMs) {
        rp.active = false;
        return;
    }
    float t = (float)el / (float)kRippleMs;
    float radius = (float)S(kRippleSizePx) * 0.5f * easeOutCubic(t);
    if (radius < 1.0f) return;
    float fade = 1.0f - t;
    fade = fade * fade;
    int peak = danger ? 55 : (primary ? 48 : 46);
    BYTE a = (BYTE)std::max(0, std::min(255, (int)(peak * fade + 0.5f)));
    COLORREF col = danger ? RGB(255, 208, 200)
                           : (primary ? C_ACCENT_INK : RGB(255, 200, 150));
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath clip;
    makeRoundPath(clip, r, corner);
    g.SetClip(&clip);
    Gdiplus::SolidBrush br(Gdiplus::Color(a, GetRValue(col), GetGValue(col), GetBValue(col)));
    float cx = (float)r.left + rp.x;
    float cy = (float)r.top + rp.y;
    g.FillEllipse(&br, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
}

static void drawButton(HDC dc, const RECT& r, const wchar_t* text, int id, bool primary, bool quiet = false) {
    bool enabled = isButtonEnabled(id);
    bool hot = enabled && g_hotButton == id;
    bool pressed = enabled && g_pressedButton == id;
    int slot = buttonSlot(id);
    bool animate = uiMotionAllowed();
    float h = animate ? g_btnHotAnim[slot] : (hot ? 1.0f : 0.0f);
    float p = animate ? g_btnPressAnim[slot] : ((pressed && hot) ? 1.0f : 0.0f);
    if (!enabled) { h = 0.0f; p = 0.0f; }
    // v4.9: transport row buttons share one height, so compact typography follows height only.
    bool compact = (r.bottom - r.top) <= S(36);
    COLORREF fill, border, fg;
    if (!enabled) {
        if (quiet || id == BTN_STOP) {
            // Idle stop (and disabled secondary controls) recede into the rail instead of
            // leaving an empty box behind.
            fill = C_INSET;
            border = C_INSET_EDGE;
            fg = C_FAINT;
        } else {
            fill = RGB(18, 27, 22);
            border = RGB(28, 40, 33);
            fg = RGB(104, 122, 110);
        }
    } else if (primary && id == BTN_STOP) {
        // v4.9: while a run is active, Stop is the only primary transport action: solid
        // crimson with light ink, clearly destructive but not the orange Start brand.
        fill = mixColor(mixColor(RGB(168, 54, 47), RGB(193, 68, 59), h), RGB(132, 38, 33), p);
        border = mixColor(RGB(214, 94, 84), RGB(236, 120, 109), h);
        fg = RGB(255, 240, 236);
    } else if (primary) {
        fill = mixColor(mixColor(C_ACCENT, C_ACCENT_HOT, h), C_ACCENT_PRESS, p);
        border = fill;
        fg = C_ACCENT_INK;
    } else if (id == BTN_STOP) {
        fill = mixColor(mixColor(g_running ? RGB(38, 22, 21) : C_RAIL,
                                 g_running ? RGB(50, 25, 23) : RGB(19, 28, 23), h),
                        g_running ? RGB(58, 27, 24) : RGB(13, 20, 16), p);
        border = mixColor(g_running ? RGB(105, 53, 49) : RGB(26, 38, 32),
                          g_running ? RGB(180, 76, 67) : RGB(72, 92, 80), h);
        fg = g_running ? mixColor(RGB(255, 177, 169), RGB(255, 210, 205), p * 0.6f)
                       : mixColor(C_FAINT, C_TEXT2, std::max(h, p));
    } else if (quiet) {
        // v4.11: quiet controls match the rounded inset card (#111d17 / #22352b).
        fill = mixColor(mixColor(RGB(17, 29, 23), RGB(25, 39, 31), h), RGB(11, 20, 15), p);
        border = mixColor(mixColor(RGB(34, 53, 43), RGB(76, 100, 84), h), C_INSET_EDGE, p);
        fg = mixColor(RGB(185, 203, 191), C_TEXT, std::max(h, p));
    } else {
        fill = mixColor(mixColor(C_TILE, RGB(23, 34, 27), h), RGB(16, 24, 20), p);
        border = mixColor(C_TILE_BORDER, RGB(86, 108, 94), h);
        fg = C_TEXT;
    }
    // FeelCurve copy-confirmation tints the quiet button and swaps its glyph to a green check.
    float copyMix = (id == BTN_COPY && g_copyOkStartMs)
                        ? (animate ? copyConfirmMix(GetTickCount64()) : 1.0f)
                        : 0.0f;
    if (copyMix > 0.0f) {
        fill = mixColor(fill, RGB(12, 28, 21), copyMix * 0.65f);
        border = mixColor(border, RGB(52, 126, 80), copyMix * 0.85f);
        fg = mixColor(fg, C_GREEN, copyMix * 0.92f);
    }
    int corner = S(primary ? (g_denseLayout ? 13 : 15) : (g_denseLayout ? 11 : 12));
    fillRound(dc, r, corner, fill, border);

    // Center icon + label together; the pair settles down 1px while pressed (pointer-down feedback).
    int pressDy = (int)(S(1) * p + 0.5f);
    HFONT labelFont = compact ? g_fontSmall : g_fontButton;
    HGDIOBJ oldF = SelectObject(dc, labelFont);
    SIZE ts = {};
    GetTextExtentPoint32W(dc, text, (int)wcslen(text), &ts);
    SelectObject(dc, oldF);
    int iconW = S(14);
    int gap = compact ? S(6) : S(8);
    int totalW = iconW + gap + ts.cx;
    int startX = r.left + ((r.right - r.left) - totalW) / 2;
    int cy = (r.top + r.bottom) / 2 + pressDy;
    int ix = startX;
    COLORREF iconFg = fg;
    if (id == BTN_COPY && copyMix > 0.01f) {
        // Keep the icon slot stationary (no width/position jump) while the copy glyph fades.
        HBRUSH eraseB = CreateSolidBrush(fill);
        RECT er = {ix - S(2), cy - S(9), ix + iconW + S(2), cy + S(9)};
        FillRect(dc, &er, eraseB);
        DeleteObject(eraseB);
        iconFg = mixColor(fg, fill, std::min(1.0f, copyMix));
    }
    HPEN iconPen = CreatePen(PS_SOLID, std::max(1, S(2)), iconFg);
    HBRUSH iconBrush = CreateSolidBrush(iconFg);
    HGDIOBJ oldPen = SelectObject(dc, iconPen);
    HGDIOBJ oldBrush = SelectObject(dc, iconBrush);
    if (id == BTN_START) {
        POINT tri[3] = {
            {ix + S(2), cy - S(6)},
            {ix + S(2), cy + S(6)},
            {ix + S(12), cy}
        };
        Polygon(dc, tri, 3);
    } else if (id == BTN_STOP) {
        RoundRect(dc, ix + S(2), cy - S(5), ix + S(12), cy + S(5), S(3), S(3));
    } else if (id == BTN_COPY) {
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, ix + S(1), cy - S(6), ix + S(9), cy + S(3), S(2), S(2));
        RoundRect(dc, ix + S(5), cy - S(3), ix + S(13), cy + S(6), S(2), S(2));
    } else if (id == BTN_OPEN) {
        POINT folder[7] = {
            {ix + S(1), cy - S(5)},
            {ix + S(6), cy - S(5)},
            {ix + S(8), cy - S(3)},
            {ix + S(13), cy - S(3)},
            {ix + S(13), cy + S(5)},
            {ix + S(1), cy + S(5)},
            {ix + S(1), cy - S(5)}
        };
        Polygon(dc, folder, 6);
    }
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(iconPen);
    DeleteObject(iconBrush);

    // FeelCurve copy-confirmation glyph morph: check mark stroke grows with copyMix.
    if (id == BTN_COPY && copyMix > 0.01f) {
        float ax = (float)(ix + S(2));
        float ay = (float)cy;
        float bx = (float)(ix + S(6));
        float by = (float)(cy + S(4));
        float cx = (float)(ix + S(12));
        float cyy = (float)(cy - S(4));
        float dx1 = bx - ax, dy1 = by - ay;
        float dx2 = cx - bx, dy2 = cyy - by;
        float l1 = std::sqrt(dx1 * dx1 + dy1 * dy1);
        float l2 = std::sqrt(dx2 * dx2 + dy2 * dy2);
        float target = (l1 + l2) * std::min(1.0f, copyMix);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::Pen cp(Gdiplus::Color(255, 94, 214, 143), std::max(2.0f, (float)S(2) * 1.25f));
        cp.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        cp.SetLineJoin(Gdiplus::LineJoinRound);
        if (target <= l1) {
            float k = (l1 > 0.001f) ? target / l1 : 0.0f;
            if (k > 0.01f) {
                Gdiplus::PointF pts[2] = {
                    Gdiplus::PointF(ax, ay),
                    Gdiplus::PointF(ax + dx1 * k, ay + dy1 * k)
                };
                g.DrawLines(&cp, pts, 2);
            }
        } else {
            float k = (l2 > 0.001f) ? (target - l1) / l2 : 0.0f;
            Gdiplus::PointF pts[3] = {
                Gdiplus::PointF(ax, ay),
                Gdiplus::PointF(bx, by),
                Gdiplus::PointF(bx + dx2 * k, by + dy2 * k)
            };
            g.DrawLines(&cp, pts, 3);
        }
    }

    RECT tr = {startX + iconW + gap, r.top + pressDy, r.right - S(8), r.bottom + pressDy};
    const wchar_t* label = (id == BTN_COPY && copyMix > 0.5f) ? L"已复制" : text;
    drawTextIn(dc, label, tr, fg, labelFont, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    drawButtonRipple(dc, r, id, primary, id == BTN_STOP, corner);

    // Keyboard focus ring: a high-contrast inner ring plus a soft accent halo, only when Tab is used.
    if (enabled && g_showFocus && g_focusButton == id) {
        int haloGrow = compact ? S(3) : S(5);
        RECT halo = {r.left - haloGrow, r.top - haloGrow, r.right + haloGrow, r.bottom + haloGrow};
        COLORREF haloCol = (id == BTN_STOP) ? RGB(116, 52, 46) : RGB(132, 76, 38);
        strokeRound(dc, halo, corner + haloGrow, haloCol, (float)std::max(1, S(1)));
        int grow = compact ? S(2) : S(3);
        RECT ring = {r.left - grow, r.top - grow, r.right + grow, r.bottom + grow};
        strokeRound(dc, ring, corner + grow, C_TEXT, (float)std::max(1, S(2)));
    }
    if (primary && id == BTN_START) drawMovingBorder(dc, r, corner);
}

static COLORREF statusColor() {
    if (g_statusText.find(L"错误") != std::wstring::npos ||
        g_statusText.find(L"丢失") != std::wstring::npos ||
        g_statusText.find(L"失败") != std::wstring::npos ||
        g_statusText.find(L"未通过") != std::wstring::npos) return C_RED;
    if (g_statusText.find(L"中止") != std::wstring::npos) return C_AMBER;
    if (g_statusText.find(L"停止") != std::wstring::npos) return C_AMBER;
    // Live measurement uses the live-blue signal, distinct from pass-green and the orange action.
    if (g_statusText.find(L"运行中") != std::wstring::npos) return C_BLUE;
    if (g_statusText.find(L"通过") != std::wstring::npos) return C_GREEN;
    if (g_statusText.find(L"完成") != std::wstring::npos) return C_GREEN;
    return C_BLUE;
}

// v4.9: instrument readout geometry. Primary FPS and the three secondary readings live in one
// right-aligned register table (label / value / fixed unit column), not a hero-number card.
// The strip chart below gets its own block only when the rail is tall enough.
struct StatsGeom {
    int headerTop;
    int headerBot;
    RECT readoutCard;   // v4.11 rounded inset card holding the four readout rows
    int roPadX;
    int tableTop;
    int tableBottom;
    int labelW;
    int unitColW;
    RECT label[4];
    RECT value[4];      // number + fixed unit column, interior to readoutCard
    RECT row[4];
    int ruleY[4];       // subtle separator lines between rows (rows 1..3)
    RECT chartBlock;    // v4.11 rounded inset chart card
    RECT chartTitle;
    RECT chartMeta;
    RECT chartPlot;
    RECT chartFoot;
    bool rich;
};

// v4.9: instrument strip chart helpers. The chart has real y/x axes (current scale max,
// midpoint, 0; -60s/-30s/now) so it reads as a measurement record rather than a decorative
// sparkline under a hero metric. Scale snaps to 1/2/2.5/5/10 * 10^n.
static float niceFpsScale(float peak) {
    float raw = std::max(10.0f, peak * 1.15f);
    float p = std::pow(10.0f, std::floor(std::log10(raw)));
    if (!(p > 0.0f)) p = 1.0f;
    float n = raw / p;
    if (n <= 1.0f) n = 1.0f;
    else if (n <= 2.0f) n = 2.0f;
    else if (n <= 2.5f) n = 2.5f;
    else if (n <= 5.0f) n = 5.0f;
    else n = 10.0f;
    return n * p;
}

static void formatScaleTick(float v, wchar_t* out, int cap) {
    if (v >= 10.0f) swprintf_s(out, cap, L"%.0f", v);
    else swprintf_s(out, cap, L"%.1f", v);
}

static void paintFpsChart(HDC dc, const StatsGeom& sg) {
    const RECT& plot = sg.chartPlot;
    int baseH = std::max(1, S(1));
    fillHairline(dc, plot.left, plot.bottom, plot.right, plot.bottom + baseH, C_HAIRLINE);

    // Time axis labels live in their own footer row under the baseline.
    if (sg.chartFoot.bottom > sg.chartFoot.top) {
        RECT fl = {sg.chartFoot.left, sg.chartFoot.top, sg.chartFoot.left + S(48), sg.chartFoot.bottom};
        RECT fm = {sg.chartFoot.left + S(48), sg.chartFoot.top, sg.chartFoot.right - S(48), sg.chartFoot.bottom};
        RECT fr = {sg.chartFoot.right - S(48), sg.chartFoot.top, sg.chartFoot.right, sg.chartFoot.bottom};
        drawTextIn(dc, L"-60s", fl, C_DIM, g_fontMono, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"-30s", fm, C_DIM, g_fontMono, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"现在", fr, C_DIM, g_fontStatLabel, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    if (g_fpsHistCount < 2) {
        RECT hint = {plot.left, plot.top, plot.right, plot.bottom};
        drawTextIn(dc, L"开始测试后记录帧率", hint, C_DIM, g_fontStatLabel,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    float peak = 0.0f;
    for (int i = 0; i < g_fpsHistCount; ++i) peak = std::max(peak, g_fpsHist[i]);
    float maxScale = niceFpsScale(peak);

    int midY = plot.bottom - (plot.bottom - plot.top) / 2;
    fillHairline(dc, plot.left, plot.top, plot.right, plot.top + baseH, RGB(23, 35, 29));
    fillHairline(dc, plot.left, midY, plot.right, midY + baseH, RGB(23, 35, 29));
    wchar_t topTxt[16], midTxt[16];
    formatScaleTick(maxScale, topTxt, 16);
    formatScaleTick(maxScale * 0.5f, midTxt, 16);
    int axisL = plot.left - S(30);
    RECT at = {axisL, plot.top - S(3), plot.left - S(5), plot.top + S(9)};
    RECT am = {axisL, midY - S(3), plot.left - S(5), midY + S(9)};
    RECT ab = {axisL, plot.bottom - S(8), plot.left - S(5), plot.bottom + S(4)};
    drawTextIn(dc, topTxt, at, C_DIM, g_fontMono, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    drawTextIn(dc, midTxt, am, C_DIM, g_fontMono, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    drawTextIn(dc, L"0", ab, C_DIM, g_fontMono, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // Short tick marks on the time baseline (no full vertical grid to keep the plot calm).
    for (int k = 1; k <= 3; ++k) {
        int tx = plot.left + (plot.right - plot.left) * k / 4;
        fillHairline(dc, tx, plot.bottom - S(4), tx, plot.bottom, RGB(34, 51, 42));
    }

    float top = (float)(plot.top + S(2));
    float bottom = (float)(plot.bottom - S(1));
    float x0 = (float)plot.left;
    float x1 = (float)(plot.right - S(2));
    Gdiplus::PointF pts[kFpsHistMax];
    // Newest sample stays on the "现在" edge; older samples extend leftwards across the
    // 60-second window, so an early run never pretends its first seconds happened at -60s.
    float stepX = (x1 - x0) / (float)(kFpsHistMax - 1);
    for (int i = 0; i < g_fpsHistCount; ++i) {
        float x = x1 - stepX * (float)(g_fpsHistCount - 1 - i);
        float y = bottom - (bottom - top) * (g_fpsHist[i] / maxScale);
        if (y < top) y = top;
        if (y > bottom) y = bottom;
        pts[i] = Gdiplus::PointF(x, y);
    }
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::PointF poly[kFpsHistMax + 2];
    poly[0] = Gdiplus::PointF(pts[0].X, bottom);
    for (int i = 0; i < g_fpsHistCount; ++i) poly[i + 1] = pts[i];
    poly[g_fpsHistCount + 1] = Gdiplus::PointF(pts[g_fpsHistCount - 1].X, bottom);
    Gdiplus::LinearGradientBrush area(Gdiplus::PointF(0, bottom), Gdiplus::PointF(0, top),
                                      Gdiplus::Color(6, 112, 199, 255), Gdiplus::Color(38, 112, 199, 255));
    g.FillPolygon(&area, poly, g_fpsHistCount + 2);
    Gdiplus::Pen pen(Gdiplus::Color(255, 112, 199, 255), std::max(1.25f, g_scale * 1.5f));
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawLines(&pen, pts, g_fpsHistCount);
    float r = std::max(1.8f, g_scale * 2.6f * 0.75f);
    Gdiplus::PointF last = pts[g_fpsHistCount - 1];
    Gdiplus::SolidBrush halo(Gdiplus::Color(48, 112, 199, 255));
    float hr = r * 2.2f;
    g.FillEllipse(&halo, last.X - hr, last.Y - hr, hr * 2, hr * 2);
    Gdiplus::SolidBrush dot(Gdiplus::Color(255, 238, 244, 238));
    g.FillEllipse(&dot, last.X - r, last.Y - r, r * 2, r * 2);
}

static StatsGeom computeStatsGeom() {
    StatsGeom sg = {};
    bool dense = g_denseLayout;
    int top = g_statsCard.top;
    int left = g_statsCard.left;
    int right = g_statsCard.right;
    int headerH = S(dense ? 18 : 20);
    sg.headerTop = top;
    sg.headerBot = top + headerH;
    int gapHeader = S(dense ? 6 : 8);
    int roPadX = S(dense ? 10 : 12);
    int roPadY = S(dense ? 4 : 5);
    int fpsH = S(dense ? 30 : 34);
    int secH = S(dense ? 21 : 22);
    int rowsH = fpsH + secH * 3;
    int roTop = sg.headerBot + gapHeader;
    int roBottom = roTop + rowsH + roPadY * 2 + S(2);
    sg.readoutCard = {left, roTop, right, roBottom};
    sg.roPadX = roPadX;
    sg.tableTop = roTop;
    sg.tableBottom = roBottom;
    sg.labelW = S(dense ? 72 : 82);
    sg.unitColW = S(dense ? 36 : 40);
    int il = left + S(1) + roPadX;
    int ir = right - S(1) - roPadX;
    int y = roTop + S(1) + roPadY;
    int heights[4] = {fpsH, secH, secH, secH};
    for (int i = 0; i < 4; ++i) {
        sg.row[i] = {il, y, ir, y + heights[i]};
        sg.label[i] = {il, y, il + sg.labelW, y + heights[i]};
        sg.value[i] = {il + sg.labelW, y, ir, y + heights[i]};
        sg.ruleY[i] = y;
        y += heights[i];
    }
    sg.rich = (g_statsCard.bottom - g_statsCard.top) >= S(220);
    if (sg.rich) {
        sg.chartBlock = {left, roBottom + S(dense ? 8 : 10), right, g_statsCard.bottom};
        int cPadX = S(dense ? 10 : 12);
        int cPadTop = S(dense ? 7 : 8);
        int cPadBot = S(dense ? 7 : 8);
        int titleTop = sg.chartBlock.top + S(1) + cPadTop;
        sg.chartTitle = {left + S(1) + cPadX, titleTop,
                         left + S(1) + cPadX + S(88), titleTop + S(18)};
        sg.chartMeta = {sg.chartTitle.right, titleTop, right - S(1) - cPadX, titleTop + S(18)};
        int plotTop = sg.chartTitle.bottom + S(dense ? 5 : 6);
        int plotBottom = sg.chartBlock.bottom - S(1) - cPadBot - S(12) - S(1);
        if (plotBottom < plotTop + S(18)) plotBottom = plotTop + S(18);
        sg.chartPlot = {sg.chartTitle.left + S(30), plotTop, right - S(1) - cPadX, plotBottom};
        sg.chartFoot = {sg.chartPlot.left, plotBottom + S(1), sg.chartPlot.right, plotBottom + S(13)};
    }
    return sg;
}

static int measureTextW(HDC dc, HFONT font, const wchar_t* text) {
    HGDIOBJ old = SelectObject(dc, font);
    SIZE sz = {};
    GetTextExtentPoint32W(dc, text, (int)wcslen(text), &sz);
    SelectObject(dc, old);
    return (int)sz.cx;
}

// v4.8: a live/pass/fail dot with a quiet state-coloured halo ring, shared by the stats
// header and the status row so status marks read identically across the rail.
static void drawSignalDot(HDC dc, int cx, int cy, COLORREF col, COLORREF surface) {
    int r = S(6);
    {
        HPEN ringPen = CreatePen(PS_SOLID, std::max(1, S(1)), mixColor(surface, col, 0.40f));
        HGDIOBJ oldP = SelectObject(dc, ringPen);
        HGDIOBJ oldB = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
        SelectObject(dc, oldB);
        SelectObject(dc, oldP);
        DeleteObject(ringPen);
    }
    int dr = std::max(1, S(3));
    HBRUSH b = CreateSolidBrush(col);
    HGDIOBJ oldB2 = SelectObject(dc, b);
    HGDIOBJ oldP2 = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, cx - dr, cy - dr, cx + dr, cy + dr);
    SelectObject(dc, oldP2);
    SelectObject(dc, oldB2);
    DeleteObject(b);
}

// v4.9: draw one register-table readout. Values are right-aligned in a fixed number column
// and units sit in a fixed left-aligned unit column so decimal points and unit baselines line
// up across rows. Over-wide numbers step down a font size; only if still too wide do they
// borrow the unit column and drop the unit. Digits are never truncated except as a last resort.
static void drawStatValue(HDC dc, int idx, const wchar_t* text, const RECT& vr, int unitColW) {
    bool dense = g_denseLayout;
    COLORREF valColor = (idx == 0) ? (g_running ? C_TEXT : RGB(224, 236, 227))
                                   : (g_running ? C_TEXT2 : RGB(190, 206, 194));
    const wchar_t* unit = (idx == 0) ? L"FPS" : (idx == 3 ? L"帧" : L"ms");
    HFONT font = (idx == 0) ? g_fontStatValue : g_fontMetric;
    int unitX = vr.right - unitColW + S(6);
    int valueRight = vr.right - unitColW - S(4);
    int availW = std::max(1, (int)(valueRight - vr.left));
    int vw = measureTextW(dc, font, text);
    if (vw > availW) {
        HFONT alt = (idx == 0) ? g_fontMetric : g_fontMetricSmall;
        int altW = measureTextW(dc, alt, text);
        if (altW < vw) { font = alt; vw = altW; }
    }
    bool showUnit = (vw <= availW);
    RECT numR = {vr.left, vr.top, showUnit ? valueRight : vr.right, vr.bottom};
    drawTextIn(dc, text, numR, valColor, font, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (showUnit) {
        int dy = (idx == 0) ? S(dense ? 2 : 3) : S(2);
        RECT ur = {unitX, vr.top + dy, vr.right, vr.bottom + dy};
        drawTextIn(dc, unit, ur, C_DIM, g_fontStatLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
}

static void paintStatsChart(HDC dc, const StatsGeom& sg) {
    if (!sg.rich) return;
    // v4.11: the chart lives in its own rounded inset card instead of a hairline-ruled block.
    fillRound(dc, sg.chartBlock, S(g_denseLayout ? 12 : 14), C_INSET, C_INSET_EDGE);
    drawTextIn(dc, L"帧率记录", sg.chartTitle, C_MUTED, g_fontStatLabel,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (g_fpsHistCount >= 2) {
        float peak = 0.0f;
        for (int i = 0; i < g_fpsHistCount; ++i) peak = std::max(peak, g_fpsHist[i]);
        wchar_t peakText[64];
        swprintf_s(peakText, L"峰值 %.1f FPS · 近 60 秒", peak);
        drawTextIn(dc, peakText, sg.chartMeta, C_DIM, g_fontStatLabel,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        drawTextIn(dc, L"近 60 秒 · 等待采样", sg.chartMeta, C_DIM, g_fontStatLabel,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    paintFpsChart(dc, sg);
}

static void paintStatsCard(HDC dc) {
    StatsGeom sg = computeStatsGeom();
    int left = g_statsCard.left;
    int right = g_statsCard.right;
    int lw = std::max(1, S(1));

    RECT titleR = {left, sg.headerTop, left + S(96), sg.headerBot};
    drawTextIn(dc, L"实时遥测", titleR, C_MUTED, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Status mark mirrors the real run state (running / passed / failed / aborted / idle).
    int touchedCount = 0;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].touched) touchedCount++;
    int finishedCount = 0;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].completed) finishedCount++;
    std::wstring mark;
    COLORREF markColor = C_MUTED;
    if (g_running) { mark = L"实时更新"; markColor = C_BLUE; }
    else if (g_testCompleted) { mark = L"全部通过"; markColor = C_GREEN; }
    else if (touchedCount > 0) {
        if (g_testAborted) { mark = L"已中止"; markColor = C_AMBER; }
        else if (finishedCount >= kTestTaskCount) { mark = L"未通过"; markColor = C_RED; }
        else { mark = L"已中止"; markColor = C_AMBER; }
    } else {
        mark = L"等待开始";
    }
    SIZE ms = {};
    HGDIOBJ oldFM = SelectObject(dc, g_fontSmall);
    GetTextExtentPoint32W(dc, mark.c_str(), (int)mark.size(), &ms);
    SelectObject(dc, oldFM);
    RECT markR = {right - ms.cx, sg.headerTop, right, sg.headerBot};
    drawTextIn(dc, mark, markR, markColor, g_fontSmall, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    int dotCx = right - (int)ms.cx - S(8) - S(3);
    int dotCy = (sg.headerTop + sg.headerBot) / 2;
    drawSignalDot(dc, dotCx, dotCy, markColor == C_MUTED ? C_DIM : markColor, C_PANEL);

    // v4.11: readout sits in a rounded inset card with very quiet inset row separators.
    fillRound(dc, sg.readoutCard, S(g_denseLayout ? 12 : 14), C_INSET, C_INSET_EDGE);
    int sepL = sg.row[0].left;
    int sepR = sg.row[0].right;
    for (int i = 1; i < 4; ++i) {
        fillHairline(dc, sepL, sg.ruleY[i], sepR, sg.ruleY[i] + lw, mixColor(C_INSET, C_TEXT, 0.06f));
    }

    const wchar_t* labels[4] = {L"帧率", L"平均帧耗时", L"最慢帧", L"渲染帧数"};
    wchar_t b1[32], b2[32], b3[32], b4[32];
    swprintf_s(b1, L"%.1f", g_statFps);
    swprintf_s(b2, L"%.2f", g_statAvgMs);
    swprintf_s(b3, L"%.2f", g_statMaxMs);
    swprintf_s(b4, L"%llu", (unsigned long long)g_statFrames);
    for (int i = 0; i < 4; ++i) {
        COLORREF labelCol = (i == 0) ? C_MUTED : C_DIM;
        drawTextIn(dc, labels[i], sg.label[i], labelCol, g_fontStatLabel,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    drawStatValue(dc, 0, b1, sg.value[0], sg.unitColW);
    const wchar_t* vals[3] = {b2, b3, b4};
    for (int i = 0; i < 3; ++i) {
        drawStatValue(dc, i + 1, vals[i], sg.value[i + 1], sg.unitColW);
    }
    paintStatsChart(dc, sg);
}

// v4.6/v4.9: 实时遥测局部刷新。运行期每秒 [stat] 更新后调用：直绘窗口 DC，只清/重画
// 4 行读数的数值+单位列，以及右侧帧率记录的全部图形区域（含峰值/坐标）；不触发整窗
// 重绘。标签、行分隔线、状态行与日志仍由任务边界整窗同步刷新。
static void paintLiveStats() {
    if (!g_main || !g_running || g_fullscreenTest) return;
    HDC dc = GetDC(g_main);
    if (!dc) return;
    wchar_t b1[32], b2[32], b3[32], b4[32];
    swprintf_s(b1, L"%.1f", g_statFps);
    swprintf_s(b2, L"%.2f", g_statAvgMs);
    swprintf_s(b3, L"%.2f", g_statMaxMs);
    swprintf_s(b4, L"%llu", (unsigned long long)g_statFrames);
    HBRUSH bg = CreateSolidBrush(C_INSET);
    StatsGeom sg = computeStatsGeom();
    const wchar_t* vals[4] = {b1, b2, b3, b4};
    for (int i = 0; i < 4; ++i) {
        RECT vr = sg.value[i];
        FillRect(dc, &vr, bg);
        drawStatValue(dc, i, vals[i], vr, sg.unitColW);
    }
    DeleteObject(bg);
    // Clearing the value+unit cells also cleared the inset row separators across the value
    // column; repaint those quiet rules so live updates keep the rounded readout intact.
    {
        int lw = std::max(1, S(1));
        for (int i = 1; i < 4; ++i) {
            fillHairline(dc, sg.row[0].left, sg.ruleY[i], sg.row[0].right, sg.ruleY[i] + lw,
                         mixColor(C_INSET, C_TEXT, 0.06f));
        }
    }
    if (sg.rich) {
        // Clear to the panel colour first, then repaint the rounded chart card so its
        // corners stay antialiased over the rail surface instead of leaving a square patch.
        HBRUSH panelBg = CreateSolidBrush(C_PANEL);
        RECT cr = sg.chartBlock;
        FillRect(dc, &cr, panelBg);
        DeleteObject(panelBg);
        paintStatsChart(dc, sg);
    }
    ReleaseDC(g_main, dc);
}

static COLORREF logLineColor(const std::wstring& s) {
    if (s.find(L"[error]") != std::wstring::npos || s.find(L"失败") != std::wstring::npos ||
        s.find(L"错误") != std::wstring::npos || s.find(L"丢失") != std::wstring::npos ||
        s.find(L"DEVICE_REMOVED") != std::wstring::npos || s.find(L"DEVICE_RESET") != std::wstring::npos ||
        s.find(L"DEVICE_HUNG") != std::wstring::npos) return C_LOG_ERROR;
    if (s.find(L"[warn]") != std::wstring::npos) return C_LOG_WARN;
    if (s.find(L"[stat]") != std::wstring::npos) return C_LOG_STAT;
    if (s.find(L"[stage]") != std::wstring::npos) return C_LOG_STAGE;
    if (s.find(L"[driver]") != std::wstring::npos || s.find(L"[kgsl]") != std::wstring::npos ||
        s.find(L"[cpu]") != std::wstring::npos || s.find(L"[joint]") != std::wstring::npos) return C_LOG_STAGE;
    if (s.find(L"[summary]") != std::wstring::npos || s.find(L"✓") != std::wstring::npos) return C_LOG_OK;
    return C_LOG_NORMAL;
}

static void paintLogCard(HDC dc) {
    // v4.11: the log console is a rounded inset card inside the rail card (soft shell pass).
    fillRound(dc, g_logCard, S(g_denseLayout ? 13 : 15), C_INSET, C_INSET_EDGE);
    int padX = S(g_denseLayout ? 11 : 13);
    int titleTop = g_logCard.top + S(g_denseLayout ? 8 : 10);
    int titleBot = titleTop + S(18);
    RECT titleR = {g_logCard.left + padX, titleTop, g_logCard.left + padX + S(96), titleBot};
    drawTextIn(dc, L"运行日志", titleR, RGB(201, 217, 206), g_fontCardTitle,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT metaR = {titleR.right + S(8), titleTop, g_logCard.right - S(g_denseLayout ? 10 : 12), titleBot};
    bool pausedFollow = !g_allLog.empty() && !g_logFollow;
    // v4.3：运行期主界面按任务边界刷新，日志区标明刷新时机，避免误以为界面卡死。
    std::wstring logMeta;
    COLORREF logMetaColor = C_DIM;
    if (pausedFollow) {
        logMeta = L"已暂停跟随 · 滚到底恢复";
        logMetaColor = C_AMBER;
    } else if (g_running) {
        logMeta = L"测量中 · 每项结束后刷新界面";
        logMetaColor = C_BLUE;
    } else {
        logMeta = L"实时写入 .log · Ctrl+C 复制";
    }
    drawTextIn(dc, logMeta, metaR, logMetaColor, g_fontStatLabel,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT body = g_logBodyRect;
    int viewW = std::max(1, (int)(body.right - body.left));
    int viewH = std::max(1, (int)(body.bottom - body.top));
    int textW = std::max(1, viewW - S(16));
    g_logViewH = viewH;

    // v4.7: Log strings can carry long unbroken paths/hashes. DrawTextW(DT_WORDBREAK) does
    // not break tokens without spaces on every platform, so overflow lines get a greedy
    // character wrap measured in the actual log font (display only; clipboard stays raw).
    auto wrapOverflowLine = [&](const std::wstring& src) -> std::wstring {
        if (src.empty()) return src;
        HGDIOBJ old = SelectObject(dc, g_fontMono);
        RECT mr = {0, 0, textW, 0};
        DrawTextW(dc, src.c_str(), (int)src.size(), &mr,
                  DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
        if ((int)mr.right <= textW) {
            SelectObject(dc, old);
            return src;
        }
        std::wstring out;
        std::wstring line;
        for (wchar_t ch : src) {
            if (ch == L'\n' || ch == L'\r') continue;
            std::wstring trial = line + ch;
            SIZE sz = {};
            GetTextExtentPoint32W(dc, trial.c_str(), (int)trial.size(), &sz);
            if (!line.empty() && (int)sz.cx > textW) {
                out += line;
                out.push_back(L'\n');
                line.assign(1, ch);
            } else {
                line.swap(trial);
            }
        }
        SelectObject(dc, old);
        out += line;
        return out;
    };

    // v4.5: 增量日志布局缓存——只测量新追加的行，宽度/字体/DPI 变化或日志裁剪时整体失效。
    if (textW != g_logLayoutTextW || g_fontMono != g_logLayoutFont ||
        g_scale != g_logLayoutScale || g_allLog.size() < g_logLayoutConsumed) {
        g_logLayoutLines.clear();
        g_logLayoutConsumed = 0;
        g_logLayoutContentH = 0;
        g_logLayoutTextW = textW;
        g_logLayoutFont = g_fontMono;
        g_logLayoutScale = g_scale;
    }
    if (g_logLayoutConsumed < g_allLog.size()) {
        HGDIOBJ old = SelectObject(dc, g_fontMono);
        size_t start = g_logLayoutConsumed;
        while (start < g_allLog.size()) {
            size_t end = g_allLog.find(L'\n', start);
            if (end == std::wstring::npos) break;  // wait for the line to be complete
            std::wstring ln = g_allLog.substr(start, end - start);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            if (!ln.empty()) {
                COLORREF lc = logLineColor(ln);
                std::wstring disp = wrapOverflowLine(ln);
                RECT mr = {0, 0, textW, 0};
                DrawTextW(dc, disp.c_str(), (int)disp.size(), &mr,
                          DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
                int lh = std::max((int)mr.bottom, S(16)) + S(4);
                CachedLogLine cl = {g_logLayoutContentH, lh, lc, std::move(disp)};
                g_logLayoutContentH += lh;
                g_logLayoutLines.push_back(std::move(cl));
            }
            start = end + 1;
            g_logLayoutConsumed = start;
        }
        SelectObject(dc, old);
    }
    int contentH = g_logLayoutContentH;
    g_logContentH = contentH;
    int maxScroll = std::max(0, contentH - viewH);
    if (g_logFollow) g_logScroll = maxScroll;
    if (g_logScroll < 0) g_logScroll = 0;
    if (g_logScroll > maxScroll) g_logScroll = maxScroll;

    int saved = SaveDC(dc);
    IntersectClipRect(dc, body.left, body.top, body.right, body.bottom);
    if (g_logLayoutLines.empty()) {
        RECT er = {body.left, body.top, body.right, body.bottom};
        drawTextIn(dc, L"暂无日志", er, C_DIM, g_fontMono, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        HGDIOBJ old = SelectObject(dc, g_fontMono);
        SetBkMode(dc, TRANSPARENT);
        for (const auto& ln : g_logLayoutLines) {
            int top = body.top - g_logScroll + ln.y;
            if (top + ln.h < body.top) continue;
            if (top > body.bottom) break;
            RECT tr = {body.left, top, body.left + textW, top + ln.h};
            SetTextColor(dc, ln.color);
            DrawTextW(dc, ln.text.c_str(), (int)ln.text.size(), &tr,
                      DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
        }
        SelectObject(dc, old);
    }
    RestoreDC(dc, saved);

    if (maxScroll > 0) {
        int sx = body.right - S(7);
        int sw = std::max(2, S(4));
        RECT track = {sx, body.top, sx + sw, body.bottom};
        fillRound(dc, track, sw / 2, RGB(20, 30, 24), RGB(20, 30, 24));
        int thumbH = std::max(S(26), (int)((long long)viewH * viewH / std::max(1, contentH)));
        int thumbY = body.top + (int)((long long)(viewH - thumbH) * g_logScroll / std::max(1, maxScroll));
        RECT thumb = {sx, thumbY, sx + sw, thumbY + thumbH};
        fillRound(dc, thumb, sw / 2, RGB(74, 92, 80), RGB(74, 92, 80));
    }
}

static void paintTaskStrip(HDC dc) {
    const RECT& sr = g_taskStripRect;
    int sw = sr.right - sr.left;
    int sh = sr.bottom - sr.top;
    if (sw < S(160) || sh < S(40)) return;

    bool dense = g_denseLayout;
    // v4.11: the whole task sequence sits in a rounded card; each phase is a rounded inset
    // lane, and each task is a rounded two-line step chip instead of a square grid cell.
    fillRound(dc, sr, S(dense ? 17 : 20), C_PANEL, C_PANEL_EDGE);
    int padX = S(dense ? 10 : 14);
    int padTop = S(dense ? 8 : 12);
    int padBot = S(dense ? 8 : 12);
    int headH = S(dense ? 20 : 22);
    int headTop = sr.top + padTop;
    RECT titleR = {sr.left + padX + S(2), headTop, sr.left + padX + S(88), headTop + headH};
    drawTextIn(dc, L"任务序列", titleR, C_TEXT2, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int done = 0, total = 0;
    double frac = 0.0;
    taskProgress(done, total, frac);
    (void)frac;  // v4.3：运行期不重绘，任务序列只在任务边界随主界面刷新
    bool anyTouched = false;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].touched) anyTouched = true;

    wchar_t meta[96];
    COLORREF metaColor = C_DIM;
    if (g_running && g_taskIndex >= 0 && g_taskIndex < kTestTaskCount) {
        swprintf_s(meta, L"任务 %d / %d · 测量中", g_taskIndex + 1, kTestTaskCount);
        metaColor = C_BLUE;
    } else if (g_testCompleted) {
        swprintf_s(meta, L"全部完成 · %d / %d 通过", g_testPassed, kTestTaskCount);
        metaColor = C_GREEN;
    } else if (anyTouched && !g_running) {
        if (g_testAborted || done < kTestTaskCount) {
            swprintf_s(meta, L"已中止 · 完成 %d / %d", done, kTestTaskCount);
            metaColor = C_AMBER;
        } else {
            swprintf_s(meta, L"未通过 · 通过 %d / %d", g_testPassed, kTestTaskCount);
            metaColor = C_RED;
        }
    } else {
        swprintf_s(meta, L"共 %d 项 · 约 %d 秒", kTestTaskCount, totalTaskSeconds());
    }
    // v4.15: 任务序列卡标题右侧的 CPU+GPU 联合压力开关（仅空闲可点击，运行中禁用变暗）。
    const RECT& tgr = g_taskJointToggleRect;
    int metaRight = sr.right - padX - S(2);
    if (tgr.right > tgr.left) {
        metaRight = tgr.left - S(8);
        bool on = g_jointStress;
        bool hot = g_hotJoint && !g_running;
        COLORREF fill = on ? mixColor(C_INSET, C_ACCENT, g_running ? 0.10f : 0.16f)
                           : (hot ? C_CHIP : C_INSET);
        COLORREF edge = on ? mixColor(C_INSET, C_ACCENT, g_running ? 0.30f : 0.55f)
                           : (hot ? C_LINE_STRONG : C_INSET_EDGE);
        fillRound(dc, tgr, S(dense ? 9 : 10), fill, edge);
        int cy = (tgr.top + tgr.bottom) / 2;
        drawSignalDot(dc, tgr.left + S(10), cy, on ? (g_running ? C_DIM : C_ACCENT) : C_FAINT, fill);
        RECT tr = {tgr.left + S(18), tgr.top, tgr.right - S(6), tgr.bottom};
        COLORREF tc = g_running ? C_DIM : (on ? C_ACCENT_HOT : C_TEXT2);
        drawTextIn(dc, on ? L"联合压力 开" : L"联合压力 关", tr, tc, g_fontMicroUI,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    RECT metaR = {titleR.right, headTop, metaRight, headTop + headH};
    drawTextIn(dc, meta, metaR, metaColor, g_fontSmall, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Three semantic phase lanes: 基础 01-03 / 压力 04-09 / 场景 10-15. Each lane is a
    // rounded inset strip; gutter = accent tick + phase name + total seconds.
    struct PhaseDef { const wchar_t* name; int first; int count; };
    static const PhaseDef phases[3] = {
        {L"基础", 0, 3},
        {L"压力", 3, 6},
        {L"场景", 9, 6},
    };
    int lanesTop = headTop + headH + S(dense ? 5 : 8);
    int lanesBottom = sr.bottom - padBot;
    int laneGap = S(dense ? 4 : 6);
    if (lanesBottom - lanesTop < S(96)) return;
    int laneH = (lanesBottom - lanesTop - laneGap * 2) / 3;
    if (laneH < S(30)) return;
    int outerL = sr.left + padX;
    int outerR = sr.right - padX;
    int gutterW = S(dense ? 58 : 66);
    int taskAreaL = outerL + gutterW;
    int taskAreaR = outerR - S(dense ? 5 : 6);
    int gapX = S(dense ? 4 : 6);
    int padL = S(dense ? 10 : 11);
    int padR = S(dense ? 8 : 9);
    int cellInsetY = S(dense ? 2 : 3);
    if (taskAreaR - taskAreaL < S(120)) return;

    struct CellGeom { int first; int count; int laneTop; int laneBot; int cellW; };
    CellGeom geo[3];
    for (int p = 0; p < 3; ++p) {
        int laneTop = lanesTop + p * (laneH + laneGap);
        int laneBot = laneTop + laneH;
        int count = phases[p].count;
        int cellW = (taskAreaR - taskAreaL - gapX * (count - 1)) / count;
        geo[p] = {phases[p].first, count, laneTop, laneBot, cellW};
    }

    for (int p = 0; p < 3; ++p) {
        const CellGeom& g = geo[p];
        RECT laneRect = {outerL, g.laneTop, outerR, g.laneBot};
        fillRound(dc, laneRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);

        // Phase gutter: brand-orange rounded tick + phase name + total seconds.
        int laneMidY = (g.laneTop + g.laneBot) / 2;
        int tickX = outerL + S(dense ? 8 : 10);
        int tickH = S(dense ? 15 : 19);
        RECT tickR = {tickX, laneMidY - tickH / 2, tickX + S(3), laneMidY + (tickH + 1) / 2};
        fillRound(dc, tickR, S(2), C_ACCENT, C_ACCENT);

        int phaseSecs = 0;
        for (int c = 0; c < g.count; ++c)
            phaseSecs += (int)(kTestTasks[g.first + c].duration + 0.5f);
        wchar_t secText[16];
        swprintf_s(secText, L"%ds", phaseSecs);
        int nameH = S(dense ? 15 : 17);
        int secH = S(dense ? 12 : 13);
        int gutterTextX = tickX + S(dense ? 8 : 9);
        int gy = g.laneTop + (laneH - (nameH + secH)) / 2;
        RECT phaseR = {gutterTextX, gy, taskAreaL - S(2), gy + nameH};
        drawTextIn(dc, phases[p].name, phaseR, C_TEXT2, g_fontMicroUI,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT secR = {gutterTextX, gy + nameH, taskAreaL - S(2), gy + nameH + secH};
        drawTextIn(dc, secText, secR, C_DIM, g_fontMicroMono,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        int cellTop = g.laneTop + cellInsetY;
        int cellBottom = g.laneBot - cellInsetY;
        int line1H = S(dense ? 16 : 18);
        int line2H = S(dense ? 13 : 14);
        int lineGap = S(dense ? 1 : 2);
        int textBlockH = line1H + lineGap + line2H;

        for (int c = 0; c < g.count; ++c) {
            int i = g.first + c;
            int x = taskAreaL + c * (g.cellW + gapX);
            RECT cell = {x, cellTop, x + g.cellW, cellBottom};
            RECT content = {cell.left + padL, cell.top, cell.right - padR, cell.bottom};
            int cy = cell.top + (cell.bottom - cell.top - textBlockH) / 2;
            RECT l1 = {content.left, cy, content.right, cy + line1H};
            RECT l2 = {content.left, cy + line1H + lineGap, content.right, cy + textBlockH};

            const TaskResultInfo& res = g_taskResults[i];
            bool active = g_running && g_taskIndex == i;
            bool passed = res.touched && res.passed;
            bool failed = res.touched && !res.passed;

            // Rounded step chip: pending keeps a quiet surface; active/pass/fail get a
            // soft tinted surface, a matching border and a rounded left status pill.
            COLORREF chipFill = C_CHIP;
            COLORREF chipEdge = C_CHIP_EDGE;
            COLORREF stripeCol = C_BG;
            bool hasStripe = false;
            if (active) {
                chipFill = mixColor(C_INSET, C_BLUE, 0.145f);
                chipEdge = mixColor(C_INSET, C_BLUE, 0.48f);
                stripeCol = C_BLUE;
                hasStripe = true;
            } else if (passed) {
                chipFill = mixColor(C_INSET, C_GREEN, 0.085f);
                chipEdge = mixColor(C_INSET, C_GREEN, 0.30f);
                stripeCol = C_GREEN;
                hasStripe = true;
            } else if (failed) {
                chipFill = mixColor(C_INSET, C_RED, 0.085f);
                chipEdge = mixColor(C_INSET, C_RED, 0.34f);
                stripeCol = C_RED;
                hasStripe = true;
            }
            fillRound(dc, cell, S(dense ? 8 : 9), chipFill, chipEdge);
            if (hasStripe) {
                RECT stripeR = {cell.left + S(4), cell.top + S(dense ? 6 : 7),
                                cell.left + S(7), cell.bottom - S(dense ? 6 : 7)};
                fillRound(dc, stripeR, S(2), stripeCol, stripeCol);
            }

            const wchar_t* stateText = L"待测";
            COLORREF fg = C_MUTED, stateCol = C_FAINT, indexCol = C_FAINT, durCol = C_DIM, markCol = C_DIM;
            if (active) {
                stateText = L"运行中";
                fg = C_TEXT; stateCol = C_BLUE; indexCol = C_BLUE; durCol = RGB(141, 180, 204); markCol = C_BLUE;
            } else if (passed) {
                stateText = L"通过";
                fg = RGB(210, 227, 215); stateCol = C_GREEN; indexCol = C_GREEN; durCol = RGB(107, 138, 118); markCol = C_GREEN;
            } else if (failed) {
                stateText = L"未通过";
                fg = RGB(244, 192, 186); stateCol = C_RED; indexCol = C_RED; durCol = RGB(156, 109, 104); markCol = C_RED;
            }

            wchar_t num[8];
            swprintf_s(num, L"%02d", i + 1);
            int idxW = measureTextW(dc, g_fontMicroMono, num);
            RECT idxR = {l1.left, l1.top, l1.left + idxW, l1.bottom};
            drawTextIn(dc, num, idxR, indexCol, g_fontMicroMono, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            const int glyphW = S(10);
            bool hasGlyph = active || passed || failed;
            int nameLeft = l1.left + idxW + S(5);
            int nameRight = l1.right - (hasGlyph ? glyphW + S(5) : 0);
            if (nameRight < nameLeft + S(12)) nameRight = nameLeft + S(12);
            RECT nameR = {nameLeft, l1.top, nameRight, l1.bottom};
            drawTextIn(dc, kTestTasks[i].name, nameR, fg, g_fontTaskName,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            if (hasGlyph) {
                int gx2 = l1.right - glyphW;
                int gy2 = l1.top + (line1H - glyphW) / 2;
                if (active) {
                    int cx = gx2 + glyphW / 2;
                    int cy2 = gy2 + glyphW / 2;
                    COLORREF activeBg = mixColor(C_INSET, C_BLUE, 0.145f);
                    int hr = S(5);
                    int dr = S(3);
                    HBRUSH halo = CreateSolidBrush(mixColor(activeBg, C_BLUE, 0.22f));
                    HGDIOBJ oldB = SelectObject(dc, halo);
                    HGDIOBJ oldP = SelectObject(dc, GetStockObject(NULL_PEN));
                    Ellipse(dc, cx - hr, cy2 - hr, cx + hr, cy2 + hr);
                    HBRUSH dot = CreateSolidBrush(C_BLUE);
                    SelectObject(dc, dot);
                    Ellipse(dc, cx - dr, cy2 - dr, cx + dr, cy2 + dr);
                    SelectObject(dc, oldP);
                    SelectObject(dc, oldB);
                    DeleteObject(halo);
                    DeleteObject(dot);
                } else {
                    HPEN gp = CreatePen(PS_SOLID, std::max(1, S(2)), markCol);
                    HGDIOBJ oldP = SelectObject(dc, gp);
                    if (passed) {
                        MoveToEx(dc, gx2 + S(1), gy2 + S(5), nullptr);
                        LineTo(dc, gx2 + S(4), gy2 + S(8));
                        LineTo(dc, gx2 + S(9), gy2 + S(2));
                    } else {
                        MoveToEx(dc, gx2 + S(2), gy2 + S(2), nullptr);
                        LineTo(dc, gx2 + S(8), gy2 + S(8));
                        MoveToEx(dc, gx2 + S(8), gy2 + S(2), nullptr);
                        LineTo(dc, gx2 + S(2), gy2 + S(8));
                    }
                    SelectObject(dc, oldP);
                    DeleteObject(gp);
                }
            }

            RECT stateR = {l2.left, l2.top, l2.right, l2.bottom};
            drawTextIn(dc, stateText, stateR, stateCol, g_fontMicroUI,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            wchar_t durText[16];
            int durSec = (int)(kTestTasks[i].duration + 0.5f);
            swprintf_s(durText, L"%ds", durSec);
            int durW = measureTextW(dc, g_fontMicroMono, durText);
            RECT durR = {l2.right - durW, l2.top, l2.right, l2.bottom};
            drawTextIn(dc, durText, durR, durCol, g_fontMicroMono,
                       DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

// v4.5: keep a single client-sized compatible bitmap and reuse it across repaints.
static HBITMAP ensurePaintBackBuffer(HDC target, int w, int h) {
    if (g_paintBackBmp && g_paintBackW == w && g_paintBackH == h) return g_paintBackBmp;
    if (g_paintBackBmp) {
        DeleteObject(g_paintBackBmp);
        g_paintBackBmp = nullptr;
        g_paintBackW = 0;
        g_paintBackH = 0;
    }
    g_paintBackBmp = CreateCompatibleBitmap(target, w, h);
    if (g_paintBackBmp) {
        g_paintBackW = w;
        g_paintBackH = h;
    }
    return g_paintBackBmp;
}

static void paintMain(HDC target, int w, int h) {
    HDC dc = CreateCompatibleDC(target);
    if (!dc) return;
    HBITMAP bmp = ensurePaintBackBuffer(target, w, h);
    if (!bmp) {
        DeleteDC(dc);
        return;
    }
    HGDIOBJ oldBmp = SelectObject(dc, bmp);

    HBRUSH bg = CreateSolidBrush(C_BG);
    RECT full = {0, 0, w, h};
    FillRect(dc, &full, bg);
    DeleteObject(bg);

    bool dense = g_denseLayout;

    // ----- v4.11 floating rounded header card (replaces full-width strip + hard rule) -----
    const RECT& hd = g_headerRect;
    int hdrH = hd.bottom - hd.top;
    int hdrPadX = S(dense ? 12 : 16);
    fillRound(dc, hd, S(dense ? 18 : 20), C_PANEL, C_PANEL_EDGE);

    // Adapter pill (measured first so the title never collides with it).
    std::wstring adapter = g_adapterDesc.empty() ? L"GPU 初始化中…" : g_adapterDesc;
    if (!g_initAttempted) adapter = L"GPU 初始化中…";
    else if (!g_d3dOk && g_driverType == L"-") adapter = L"未检测到 GPU";
    SIZE ts = {};
    HGDIOBJ oldF = SelectObject(dc, g_fontSmall);
    GetTextExtentPoint32W(dc, adapter.c_str(), (int)adapter.size(), &ts);
    SelectObject(dc, oldF);
    int pillW = std::min(S(dense ? 300 : 340), std::max(S(dense ? 110 : 140), (int)ts.cx + S(dense ? 34 : 38)));
    int pillH = S(dense ? 28 : 30);
    int pillTop = hd.top + (hdrH - pillH) / 2;
    int pillRight = hd.right - hdrPadX;
    RECT pill = {pillRight - pillW, pillTop, pillRight, pillTop + pillH};

    // Brand mark: orange tile with a pulse trace (single signature element, no ornament).
    int logoSize = S(dense ? 26 : 30);
    int logoTop = hd.top + (hdrH - logoSize) / 2;
    RECT logo = {hd.left + hdrPadX, logoTop, hd.left + hdrPadX + logoSize, logoTop + logoSize};
    fillRound(dc, logo, S(dense ? 9 : 10), C_ACCENT, C_ACCENT);
    {
        float lx = (float)logo.left + S(6);
        float rx = (float)logo.right - S(6);
        float midY = (float)(logo.top + logo.bottom) / 2.0f;
        float amp = (float)S(dense ? 4 : 5);
        Gdiplus::PointF pts[8];
        pts[0] = Gdiplus::PointF(lx, midY);
        pts[1] = Gdiplus::PointF(lx + (rx - lx) * 0.24f, midY);
        pts[2] = Gdiplus::PointF(lx + (rx - lx) * 0.34f, midY - amp);
        pts[3] = Gdiplus::PointF(lx + (rx - lx) * 0.45f, midY + amp);
        pts[4] = Gdiplus::PointF(lx + (rx - lx) * 0.55f, midY);
        pts[5] = Gdiplus::PointF(lx + (rx - lx) * 0.72f, midY);
        pts[6] = Gdiplus::PointF(lx + (rx - lx) * 0.82f, midY - amp * 0.65f);
        pts[7] = Gdiplus::PointF(rx, midY);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(C_ACCENT_INK), GetGValue(C_ACCENT_INK), GetBValue(C_ACCENT_INK)),
                         std::max(1.5f, S(2) * 0.85f));
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLines(&pen, pts, 8);
    }

    int titleLeft = hd.left + hdrPadX + logoSize + S(dense ? 10 : 12);
    int titleRight = std::max(titleLeft + S(100), (int)pill.left - S(12));
    RECT titleR = {titleLeft, hd.top + S(dense ? 2 : 8), titleRight, hd.top + S(dense ? 27 : 35)};
    // Two-tone wordmark: "A825" carries the signal orange, the descriptor stays quiet white.
    int wA = measureTextW(dc, g_fontTitle, L"A825");
    RECT aR = {titleLeft, titleR.top, std::min(titleRight, titleLeft + wA + S(2)), titleR.bottom};
    drawTextIn(dc, L"A825", aR, C_ACCENT, g_fontTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT restR = {titleLeft + wA + S(1), titleR.top, titleRight, titleR.bottom};
    drawTextIn(dc, L" GPU 渲染自测", restR, C_TEXT, g_fontTitle,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT subR = {titleLeft + S(1), hd.top + S(dense ? 27 : 35), titleRight, hd.top + S(dense ? 43 : 53)};
    drawTextIn(dc, L"Adreno 825 · Windows ARM64 · D3D11 压力自测", subR, C_DIM, g_fontSubtitle,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    fillRound(dc, pill, pillH / 2, C_INSET, C_INSET_EDGE);
    {
        COLORREF pillCol = (g_driverType.find(L"WARP") != std::wstring::npos) ? C_AMBER : (g_d3dOk ? C_GREEN : C_DIM);
        int pcx = pill.left + S(15);
        int pcy = (pill.top + pill.bottom) / 2;
        drawSignalDot(dc, pcx, pcy, pillCol, C_INSET);
        RECT pillText = {pill.left + S(26), pill.top, pill.right - S(10), pill.bottom};
        drawTextIn(dc, adapter, pillText, RGB(188, 205, 193), g_fontSmall,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // ----- v4.11 right rail card background (drawn before contents so all sections share it) -----
    fillRound(dc, g_railRect, S(dense ? 20 : 22), C_PANEL, C_PANEL_EDGE);

    // ----- v4.11 left stage card: rounded panel + padded header + rounded viewport -----
    const RECT& sc = g_stageCardRect;
    fillRound(dc, sc, S(dense ? 18 : 20), C_PANEL, C_PANEL_EDGE);
    int scPadX = S(dense ? 8 : 10);
    int capTop = sc.top + S(dense ? 7 : 9);
    int capBottom = capTop + S(dense ? 24 : 30);
    RECT capR = {sc.left + scPadX + S(3), capTop, sc.left + scPadX + S(108), capBottom};
    drawTextIn(dc, L"实时渲染预览", capR, C_TEXT2, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT infoR = {capR.right + S(8), capTop, sc.right - scPadX - S(3), capBottom};
    wchar_t info[160];
    if (g_d3dOk) {
        if (!g_running) {
            bool anyDone = false;
            for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].touched) anyDone = true;
            if (g_testCompleted) swprintf_s(info, L"测试完成 · 预览输出 %ux%u", g_backW, g_backH);
            else if (g_testAborted) swprintf_s(info, L"已中止 · 预览输出 %ux%u", g_backW, g_backH);
            else if (anyDone) swprintf_s(info, L"未通过 · 预览输出 %ux%u", g_backW, g_backH);
            else if (g_backW > 0) swprintf_s(info, L"就绪 · 预览输出 %ux%u", g_backW, g_backH);
            else swprintf_s(info, L"就绪");
        } else {
            switch (g_curKind) {
                case TK_CAPS:
                    swprintf_s(info, L"驱动体检 PASS %d · FAIL %d", g_compatPass, g_compatFail);
                    break;
                case TK_CLEAR:
                    swprintf_s(info, L"呈现检查 · Present(0,0)");
                    break;
                case TK_SCENE3D:
                case TK_LOOPS:
                    swprintf_s(info, L"3D 场景 %u 实例 · 输出 %ux%u", k3dInstances, g_backW, g_backH);
                    break;
                case TK_ADAPTIVE:
                    swprintf_s(info, L"3D 变载 %d 实例 · 输出 %ux%u", g_adaptInstances, g_backW, g_backH);
                    break;
                case TK_FUR:
                case TK_SUSTAINED:
                    swprintf_s(info, L"毛绒圆环 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_VRAM:
                    swprintf_s(info, L"显存校验 1024×1024 · 输出 %ux%u", g_backW, g_backH);
                    break;
                case TK_SCALING:
                    swprintf_s(info, L"缩放切换 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_RAYMARCH:
                    swprintf_s(info, L"光追极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_OCEAN:
                    swprintf_s(info, L"海岸极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_MANDELBULB:
                    swprintf_s(info, L"分形极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_NEBULA:
                    swprintf_s(info, L"星云极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_SPACE:
                    swprintf_s(info, L"行星极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                case TK_CITY:
                    swprintf_s(info, L"霓虹极限 · 渲染区 %ux%u · 输出 %ux%u", g_renderW, g_renderH, g_backW, g_backH);
                    break;
                default:
                    swprintf_s(info, L"%d 次迭代 · 渲染区 %ux%u · 输出 %ux%u",
                               g_iterations, g_renderW, g_renderH, g_backW, g_backH);
                    break;
            }
        }
    } else {
        swprintf_s(info, L"等待 D3D11 初始化");
    }
    drawTextIn(dc, info, infoR, C_DIM, g_fontSmall, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Rounded viewport frame; the D3D child window sits on the 1px inset render rect and is
    // clipped to a matching rounded window region in layoutControls().
    fillRound(dc, g_stageFrameRect, S(dense ? 12 : 14), C_STAGE, C_INSET_EDGE);

    paintTaskStrip(dc);

    // ----- Right rail: rounded telemetry / status / log / transport cards -----
    paintStatsCard(dc);

    {
        // v4.11 status strip is a rounded inset card; progress rail segments are pills.
        fillRound(dc, g_statusRect, S(dense ? 12 : 13), C_INSET, C_INSET_EDGE);
        COLORREF scCol = statusColor();
        int stPadX = S(dense ? 12 : 14);
        int railH = S(3);
        int railBottom = g_statusRect.bottom - S(dense ? 6 : 7);
        int railTop = railBottom - railH;
        int railLeft = g_statusRect.left + stPadX;
        int railRight = g_statusRect.right - stPadX;
        int textTop = g_statusRect.top + S(dense ? 5 : 6);
        int textBot = std::max(textTop + S(12), railTop - S(dense ? 2 : 3));
        int cy = (textTop + textBot) / 2;
        int cx = g_statusRect.left + stPadX + S(4);
        drawSignalDot(dc, cx, cy, scCol, C_INSET);
        RECT hintR = {g_statusRect.right - stPadX - S(72), textTop, g_statusRect.right - stPadX, textBot};
        drawTextIn(dc, L"空格 启停", hintR, C_DIM, g_fontStatLabel,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        RECT sr = {cx + S(12), textTop, hintR.left - S(6), textBot};
        drawTextIn(dc, g_statusText, sr, C_TEXT2, g_fontSmall,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // v4.4：状态条底部 15 段任务进度轨（FeelCurve progress-steps 静态分段表达），
        // 每项完成/失败/中止/运行中颜色与任务序列一致，只在任务边界随主界面同步刷新。
        int railGap = S(3);
        int segW = (railRight - railLeft - railGap * (kTestTaskCount - 1)) / kTestTaskCount;
        if (segW >= 1 && railRight > railLeft) {
            HBRUSH bPending = CreateSolidBrush(RGB(28, 42, 34));
            HBRUSH bActive = CreateSolidBrush(C_BLUE);
            HBRUSH bPass = CreateSolidBrush(C_GREEN);
            HBRUSH bFail = CreateSolidBrush(C_RED);
            HBRUSH bWarn = CreateSolidBrush(C_AMBER);
            HGDIOBJ oldPenSt = SelectObject(dc, GetStockObject(NULL_PEN));
            int roundD = std::max(2, railH);
            int x = railLeft;
            for (int i = 0; i < kTestTaskCount; ++i) {
                const TaskResultInfo& res = g_taskResults[i];
                bool activeSeg = g_running && g_taskIndex == i;
                HBRUSH br = bPending;
                if (res.completed) br = res.passed ? bPass : bFail;
                else if (activeSeg) br = bActive;
                else if (res.touched) br = bWarn;
                int segR = (i == kTestTaskCount - 1) ? railRight : x + segW;
                if (segR > x) {
                    HGDIOBJ oldBr = SelectObject(dc, br);
                    RoundRect(dc, x, railTop, std::min(railRight, segR), railTop + railH, roundD, roundD);
                    SelectObject(dc, oldBr);
                }
                x += segW + railGap;
            }
            SelectObject(dc, oldPenSt);
            DeleteObject(bPending);
            DeleteObject(bActive);
            DeleteObject(bPass);
            DeleteObject(bFail);
            DeleteObject(bWarn);
        }
    }

    paintLogCard(dc);

    // v4.9/v4.11: transport footer at the bottom of the rail card. Start (idle, orange) and
    // Stop (running, solid crimson) share one primary slot, followed by two quiet utilities.
    {
        if (g_running) {
            drawButton(dc, g_rectStop, L"停止测试", BTN_STOP, true);
        } else {
            drawButton(dc, g_rectStart, L"开始测试", BTN_START, true);
        }
        drawButton(dc, g_rectCopy, L"复制日志", BTN_COPY, false, true);
        drawButton(dc, g_rectOpen, L"打开目录", BTN_OPEN, false, true);
    }

    // v4.4 FeelCurve toast-exit: 220ms slide-in from -16px, 2600ms hold, 190ms slide-out to
    // +16px with fade. Snaps to static during a benchmark run, with reduced motion, or when
    // full-window repaints are slow, so the toast never keeps a fast paint loop alive.
    if (!g_toastText.empty()) {
        ULONGLONG now = GetTickCount64();
        bool animateToast = uiMotionAllowed();
        ULONGLONG endAll = g_toastUntil + (animateToast ? (ULONGLONG)kToastExitMs : 0);
        if (now < endAll) {
            float alpha = 1.0f;
            float slide = 0.0f;
            if (animateToast) {
                float enterT = 0.0f;
                if (now > g_toastStart) enterT = (float)(now - g_toastStart) / (float)kToastEnterMs;
                enterT = std::max(0.0f, std::min(1.0f, enterT));
                float exitT = 0.0f;
                if (now > g_toastUntil) exitT = (float)(now - g_toastUntil) / (float)kToastExitMs;
                exitT = std::max(0.0f, std::min(1.0f, exitT));
                float enterAlpha = easeOutCubic(enterT);
                float enterSlide = 1.0f - easeOutQuart(enterT);
                float exitEase = easeInCubic(exitT);
                alpha = enterAlpha * (1.0f - exitEase);
                slide = -S(kToastTravelPx) * enterSlide + S(kToastTravelPx) * exitEase;
            }
            if (alpha > 0.01f) {
                HGDIOBJ old = SelectObject(dc, g_fontSmall);
                SIZE ts2 = {};
                GetTextExtentPoint32W(dc, g_toastText.c_str(), (int)g_toastText.size(), &ts2);
                SelectObject(dc, old);
                int tw = std::min((int)ts2.cx + S(30), w - S(32));
                int th = S(32);
                int tx = (w - tw) / 2 + (int)(slide + (slide >= 0.0f ? 0.5f : -0.5f));
                int ty = h - S(28) - th;
                RECT tr = {tx, ty, tx + tw, ty + th};
                fillRoundAlpha(dc, tr, S(16), RGB(26, 36, 30), (int)(238 * alpha),
                               RGB(255, 138, 61), (int)(150 * alpha));
                drawTextIn(dc, g_toastText, tr, mixColor(C_CARD, C_TEXT, alpha), g_fontSmall,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
    }

    BitBlt(target, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBmp);
    DeleteDC(dc);
}

// v4.4: 记录整窗 GDI+ 绘制耗时。PocketNT 250% 缩放下单次整窗绘制可达 0.5–1.7 s，
// 若仍播放 15 ms 定时器驱动的微动效会形成持续卡顿；绘制 >75 ms 自动切换静态（<35 ms 恢复）。
static void recordUiPaintTime(double ms) {
    g_lastUiPaintMs = ms;
    if (!g_slowUiPaint && ms > 75.0) g_slowUiPaint = true;
    else if (g_slowUiPaint && ms < 35.0) g_slowUiPaint = false;
}

// v4.3：任务边界同步绘制主窗口。直接取窗口 DC 全量绘制并 ValidateRect，
// 不经过 WM_PAINT 队列——运行期主循环会丢弃排队的 WM_PAINT，任务边界需要确定性刷新；
// 调用方在计时开始前调用，因此这里的 GDI+ 绘制耗时不会计入帧间隔或任务时长。
static void paintMainWindowNow() {
    if (!g_main || g_fullscreenTest) return;
    RECT rc;
    GetClientRect(g_main, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    HDC dc = GetDC(g_main);
    if (!dc) return;
    double t0 = nowSec();
    paintMain(dc, w, h);
    recordUiPaintTime((nowSec() - t0) * 1000.0);
    ReleaseDC(g_main, dc);
    ValidateRect(g_main, nullptr);
}

static void paintRenderIdle(HDC dc, const RECT& rc) {
    HBRUSH bg = CreateSolidBrush(C_STAGE);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    // Measuring-grid backdrop: this viewport is the benchmark surface itself.
    if (w > S(120) && h > S(120)) {
        HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(15, 24, 19));
        HGDIOBJ oldP = SelectObject(dc, gridPen);
        for (int x = rc.left + S(36); x < rc.right; x += S(36)) {
            MoveToEx(dc, x, rc.top, nullptr);
            LineTo(dc, x, rc.bottom);
        }
        for (int y = rc.top + S(36); y < rc.bottom; y += S(36)) {
            MoveToEx(dc, rc.left, y, nullptr);
            LineTo(dc, rc.right, y);
        }
        SelectObject(dc, oldP);
        DeleteObject(gridPen);
    }

    // Instrument-style corner brackets.
    {
        HPEN brPen = CreatePen(PS_SOLID, std::max(1, S(1)), RGB(44, 63, 52));
        HGDIOBJ oldBP = SelectObject(dc, brPen);
        int in = S(14), arm = S(18);
        int l = rc.left + in, t = rc.top + in, r = rc.right - in, b = rc.bottom - in;
        MoveToEx(dc, l, t + arm, nullptr); LineTo(dc, l, t); LineTo(dc, l + arm, t);
        MoveToEx(dc, r - arm, t, nullptr); LineTo(dc, r, t); LineTo(dc, r, t + arm);
        MoveToEx(dc, l, b - arm, nullptr); LineTo(dc, l, b); LineTo(dc, l + arm, b);
        MoveToEx(dc, r - arm, b, nullptr); LineTo(dc, r, b); LineTo(dc, r, b - arm);
        SelectObject(dc, oldBP);
        DeleteObject(brPen);
    }

    bool failedInit = g_initAttempted && !g_d3dOk;
    int done = 0, total = 0;
    double frac = 0.0;
    taskProgress(done, total, frac);
    bool anyTouched = false;
    for (int i = 0; i < kTestTaskCount; ++i) if (g_taskResults[i].touched) anyTouched = true;
    bool testPassed = g_d3dOk && g_testCompleted;
    bool testFailed = g_d3dOk && !g_running && !g_testCompleted && !g_testAborted && anyTouched && done >= total;
    bool testAborted = g_d3dOk && !g_running && !g_testCompleted && (g_testAborted || (anyTouched && done < total));

    COLORREF stateAc = (failedInit || testFailed) ? C_RED : testPassed ? C_GREEN : testAborted ? C_AMBER : C_BLUE;
    const wchar_t* stageTag = failedInit ? L"渲染舞台 · 初始化失败"
                              : testPassed ? L"渲染舞台 · 已完成"
                              : testFailed ? L"渲染舞台 · 未通过"
                              : testAborted ? L"渲染舞台 · 已中止"
                              : L"渲染舞台 · 待机";
    RECT tagR = {rc.left + S(22), rc.top + S(12), rc.left + S(250), rc.top + S(30)};
    drawTextIn(dc, stageTag, tagR, C_DIM, g_fontSmall, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int cx = rc.left + w / 2;
    int cy = rc.top + h / 2;
    bool showPulse = h > S(140);
    int pulseH = S(44);
    int pulseW = std::min(S(240), std::max(S(120), w - S(80)));
    int startY = cy - (showPulse ? S(58) : S(22));
    if (showPulse) {
        int left = cx - pulseW / 2;
        int baseY = startY + pulseH / 2;
        // State waveform: an instrument trace that changes shape with the run result.
        Gdiplus::PointF pts[24];
        int n = 0;
        auto push = [&](float xf, float yf) {
            if (n < 24) pts[n++] = Gdiplus::PointF((float)left + pulseW * xf, (float)baseY - pulseH * 0.36f * yf);
        };
        if (testPassed) {
            push(0,0); push(.17f,0); push(.22f,1); push(.27f,-.7f); push(.32f,0);
            push(.45f,0); push(.50f,1); push(.55f,-.7f); push(.60f,0);
            push(.73f,0); push(.78f,1); push(.83f,-.7f); push(.88f,0); push(1,0);
        } else if (testFailed || failedInit) {
            push(0,0); push(.30f,0); push(.35f,1); push(.40f,-1); push(.45f,.35f); push(.50f,0); push(1,0);
        } else if (testAborted) {
            push(0,0); push(.16f,0); push(.21f,1); push(.26f,-.7f); push(.31f,0);
            push(.44f,0); push(.49f,.8f); push(.54f,-.4f); push(.59f,0); push(1,0);
        } else {
            push(0,0); push(.28f,0); push(.33f,1); push(.38f,-.6f); push(.43f,0);
            push(.64f,0); push(.69f,.9f); push(.74f,-.5f); push(.79f,0); push(1,0);
        }
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::Pen basePen(Gdiplus::Color(255, 29, 45, 36), std::max(1.0f, (float)S(1)));
        g.DrawLine(&basePen, left, baseY, left + pulseW, baseY);
        Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(stateAc), GetGValue(stateAc), GetBValue(stateAc)),
                         std::max(1.5f, S(2) * 0.9f));
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        if (n >= 2) g.DrawLines(&pen, pts, n);
    }

    RECT t1 = {rc.left + S(24), startY + (showPulse ? S(52) : 0), rc.right - S(24), startY + (showPulse ? S(80) : S(28))};
    RECT t2 = {rc.left + S(24), t1.bottom + S(6), rc.right - S(24), t1.bottom + S(26)};
    if (failedInit) {
        drawTextIn(dc, L"D3D11 初始化失败", t1, C_RED, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"请查看右侧运行日志中的 [d3d] 错误信息", t2, C_MUTED, g_fontSmall,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (testPassed) {
        wchar_t subText[96];
        swprintf_s(subText, L"%d 项任务全部通过 · 点击「开始测试」重新运行", kTestTaskCount);
        drawTextIn(dc, L"压力测试通过", t1, C_GREEN, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, subText, t2, C_MUTED, g_fontSmall, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (testFailed || testAborted) {
        wchar_t subText[128];
        if (testFailed) {
            swprintf_s(subText, L"通过 %d/%d 项 · 点击「开始测试」重新运行", g_testPassed, total);
            drawTextIn(dc, L"压力测试未通过", t1, C_RED, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            swprintf_s(subText, L"已完成 %d/%d 项 · 点击「开始测试」重新运行", done, total);
            drawTextIn(dc, L"压力测试已中止", t1, C_AMBER, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        drawTextIn(dc, subText, t2, C_MUTED, g_fontSmall, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        wchar_t subText[128];
        drawTextIn(dc, L"等待开始测试", t1, C_TEXT, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        swprintf_s(subText, L"点击「开始测试」运行 %d 项任务（驱动体检 + 真 3D 压力 + 6 个第三方场景），约 %d 秒后自动停止", kTestTaskCount, totalTaskSeconds());
        drawTextIn(dc, subText, t2, C_MUTED, g_fontSmall,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // Viewport footer readout (measured so the two sides never collide on narrow windows).
    // Hidden in dense layout so the shorter viewport stays uncluttered.
    if (h > S(300)) {
        RECT footR = {rc.right - S(240), rc.bottom - S(28), rc.right - S(18), rc.bottom - S(10)};
        drawTextIn(dc, L"D3D11 · BGRA8 · PRESENT(0,0)", footR, C_DIM, g_fontMono,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT footL = {rc.left + S(18), rc.bottom - S(28), footR.left - S(10), rc.bottom - S(10)};
        wchar_t leftText[160];
        swprintf_s(leftText, L"驱动体检 + 压力测试 %d 项 · 约 %d 秒 · 渲染上限 %ux%u", kTestTaskCount, totalTaskSeconds(), kMaxRenderW, kMaxRenderH);
        drawTextIn(dc, leftText, footL, C_DIM, g_fontSmall, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void layoutControls(int w, int h) {
    bool dense = h < S(620);
    g_denseLayout = dense;
    if (g_fullscreenTest) {
        // v4.13: 测试全屏模式渲染子窗口铺满整个客户区，不保留舞台圆角与仪表盘区域。
        g_stageFrameRect = {0, 0, w, h};
        g_renderRect = {0, 0, w, h};
        if (g_render) {
            MoveWindow(g_render, 0, 0, std::max(1, w), std::max(1, h), TRUE);
            SetWindowRgn(g_render, nullptr, TRUE);
        }
        return;
    }
    // v4.11 soft-instrument shell: floating rounded header, stage card, task card and rail
    // card on the window background. Inner content keeps the same semantic order as v4.10.
    int outerX = dense ? S(10) : S(14);
    int outerTop = dense ? S(8) : S(12);
    int outerBottom = dense ? S(10) : S(14);
    int headerH = dense ? S(46) : S(62);
    int headerGap = dense ? S(8) : S(12);
    g_headerRect = {outerX, outerTop, std::max(outerX + S(240), w - outerX), outerTop + headerH};
    int mainTop = g_headerRect.bottom + headerGap;
    int mainBottom = std::max(mainTop + S(160), h - outerBottom);

    int railW = dense ? S(356) : S(402);
    int gapMain = dense ? S(10) : S(14);
    int usableW = std::max(S(1), w - outerX * 2);
    if (usableW - railW - gapMain < S(420)) {
        railW = std::max(S(300), usableW - gapMain - S(420));
    }
    int railR = std::max(outerX + S(200), w - outerX);
    int railX = railR - railW;
    int leftL = outerX;
    int leftR = std::max(leftL + S(200), railX - gapMain);
    g_railRect = {railX, mainTop, railR, mainBottom};

    // Left column: rounded stage card + rounded task card.
    int taskH = dense ? S(163) : S(204);
    int gapST = dense ? S(8) : S(12);
    int taskTop = mainBottom - taskH;
    g_taskStripRect = {leftL, taskTop, leftR, mainBottom};
    {
        int tPadX = S(dense ? 10 : 14);
        int tPadTop = S(dense ? 8 : 12);
        int tW = S(dense ? 100 : 116);
        int tH = S(dense ? 20 : 22);
        int tRight = g_taskStripRect.right - tPadX - S(2);
        g_taskJointToggleRect = {tRight - tW, g_taskStripRect.top + tPadTop, tRight, g_taskStripRect.top + tPadTop + tH};
    }
    g_stageCardRect = {leftL, mainTop, leftR, std::max(mainTop + S(80), taskTop - gapST)};
    g_canvasCard = g_stageCardRect;

    int scPadX = dense ? S(8) : S(10);
    int scPadTop = dense ? S(7) : S(9);
    int scPadBot = dense ? S(8) : S(10);
    int stageHeadH = dense ? S(24) : S(30);
    int stageHeadGap = dense ? S(4) : S(6);
    int stageTop = g_stageCardRect.top + scPadTop + stageHeadH + stageHeadGap;
    int stageBottom = std::max(stageTop + S(60), (int)(g_stageCardRect.bottom - scPadBot));
    g_stageFrameRect = {leftL + scPadX, stageTop, leftR - scPadX, stageBottom};
    int lw = std::max(1, S(1));
    g_renderRect = {g_stageFrameRect.left + lw, g_stageFrameRect.top + lw,
                    g_stageFrameRect.right - lw, g_stageFrameRect.bottom - lw};
    if (g_render) {
        int rw = std::max(1, (int)(g_renderRect.right - g_renderRect.left));
        int rh = std::max(1, (int)(g_renderRect.bottom - g_renderRect.top));
        MoveWindow(g_render, g_renderRect.left, g_renderRect.top, rw, rh, TRUE);
        // Clip the D3D child window to match the rounded viewport frame. The region only
        // affects compositing; the swap-chain size and all D3D calls remain unchanged.
        int rr = std::max(2, S(dense ? 24 : 28));
        HRGN clip = CreateRoundRectRgn(0, 0, rw + 1, rh + 1, rr, rr);
        if (clip) {
            if (!SetWindowRgn(g_render, clip, TRUE)) DeleteObject(clip);
        }
    }

    // Right rail inner padding.
    int rPadX = dense ? S(12) : S(16);
    int rPadY = dense ? S(11) : S(14);
    int innerL = railX + rPadX;
    int innerR = railR - rPadX;
    int innerTop = mainTop + rPadY;
    int innerBottom = mainBottom - rPadY;
    int railContentH = std::max(S(1), innerBottom - innerTop);
    int statsH;
    if (dense) {
        statsH = S(127);   // header 18 + gap 6 + readout card (rows 30/21/21/21 + padding)
    } else {
        statsH = (railContentH >= S(600)) ? S(252) : S(140);
    }
    g_statsCard = {innerL, innerTop, innerR, innerTop + statsH};

    int y = g_statsCard.bottom + S(dense ? 8 : 12);
    int statusH = S(dense ? 36 : 42);
    g_statusRect = {innerL, y, innerR, y + statusH};
    y += statusH + S(dense ? 8 : 12);

    // Transport footer anchored inside the rail card; the rounded log card takes the rest.
    int footerH = dense ? S(38) : S(44);
    int footerTop = innerBottom - footerH;
    int footerGap = dense ? S(8) : S(12);
    g_logCard = {innerL, y, innerR, footerTop - footerGap};
    int logPadTop = dense ? S(8) : S(10);
    int logPadBot = dense ? S(8) : S(10);
    int logPadX = dense ? S(11) : S(13);
    int logHeadH = dense ? S(20) : S(22);
    int logBodyGap = dense ? S(5) : S(6);
    if (g_logCard.bottom < g_logCard.top + logPadTop + logHeadH + logBodyGap + S(18) + logPadBot) {
        g_logCard.bottom = g_logCard.top + logPadTop + logHeadH + logBodyGap + S(18) + logPadBot;
    }
    g_logBodyRect = {innerL + logPadX, g_logCard.top + logPadTop + logHeadH + logBodyGap,
                     innerR - (dense ? S(10) : S(12)), g_logCard.bottom - logPadBot};
    if (g_logBodyRect.bottom <= g_logBodyRect.top) g_logBodyRect.bottom = g_logBodyRect.top + 1;

    int footerGapX = S(dense ? 7 : 8);
    int innerW = std::max(1, innerR - innerL);
    int primW = (innerW * 42) / 100;
    if (primW < S(112)) primW = std::min(innerW, S(112));
    g_rectStart = {innerL, footerTop, innerL + primW, innerBottom};
    g_rectStop = g_rectStart;
    int secL = innerL + primW + footerGapX;
    int secW = std::max(1, (innerR - secL - footerGapX) / 2);
    g_rectCopy = {secL, footerTop, secL + secW, innerBottom};
    g_rectOpen = {secL + secW + footerGapX, footerTop, innerR, innerBottom};
}

static const RECT& buttonRectFor(int id) {
    switch (id) {
        case BTN_START: return g_rectStart;
        case BTN_STOP: return g_rectStop;
        case BTN_COPY: return g_rectCopy;
        case BTN_OPEN: return g_rectOpen;
        default: return g_rectStart;
    }
}

// FeelCurve click-ripple origin: pointer press point for mouse, button center for keyboard.
static void startClickRippleAt(int id, int x, int y) {
    if (!uiMotionAllowed() || id < BTN_START || id > BTN_OPEN) return;
    const RECT& r = buttonRectFor(id);
    if (r.right <= r.left || r.bottom <= r.top) return;
    int cx = std::max((int)r.left + 1, std::min((int)r.right - 1, x));
    int cy = std::max((int)r.top + 1, std::min((int)r.bottom - 1, y));
    ButtonRipple& rp = g_btnRipple[id];
    rp.active = true;
    rp.x = (float)(cx - r.left);
    rp.y = (float)(cy - r.top);
    rp.startMs = GetTickCount64();
    kickUiAnimation();
}

static void startClickRippleCenter(int id) {
    const RECT& r = buttonRectFor(id);
    startClickRippleAt(id, (r.left + r.right) / 2, (r.top + r.bottom) / 2);
}

static bool copyLogToClipboard() {
    if (!OpenClipboard(g_main)) {
        // Failure immediately restores the copy glyph (no success state).
        g_copyOkStartMs = 0;
        g_copyStaticHold = false;
        if (g_main) KillTimer(g_main, 3);
        showToast(L"无法打开剪贴板");
        return false;
    }
    EmptyClipboard();
    size_t bytes = (g_allLog.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (hMem) {
        void* p = GlobalLock(hMem);
        if (p) {
            memcpy(p, g_allLog.c_str(), bytes);
            GlobalUnlock(hMem);
            ok = SetClipboardData(CF_UNICODETEXT, hMem) != nullptr;
        }
        if (!ok) GlobalFree(hMem);
    }
    CloseClipboard();
    if (ok) {
        startCopyConfirmation();
        showToast(L"日志已复制到剪贴板");
    } else {
        g_copyOkStartMs = 0;
        g_copyStaticHold = false;
        if (g_main) KillTimer(g_main, 3);
        showToast(L"复制日志失败");
    }
    return ok;
}

static void openLogFolder() {
    if (g_logDir.empty()) {
        showToast(L"日志目录尚未创建");
        return;
    }
    ShellExecuteW(g_main, L"open", g_logDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    showToast(L"已打开日志文件夹");
}

static void activateButton(int id) {
    switch (id) {
        case BTN_START: startTest(); break;
        case BTN_STOP: stopTest(); break;
        case BTN_COPY: copyLogToClipboard(); break;
        case BTN_OPEN: openLogFolder(); break;
    }
    if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
}

static void cycleFocus(bool backwards) {
    static const int order[4] = {BTN_START, BTN_STOP, BTN_COPY, BTN_OPEN};
    int cur = -1;
    for (int i = 0; i < 4; ++i) if (order[i] == g_focusButton) cur = i;
    for (int step = 1; step <= 4; ++step) {
        int idx = (cur + (backwards ? -step : step)) % 4;
        if (idx < 0) idx += 4;
        int id = order[idx];
        if (isButtonEnabled(id)) {
            g_focusButton = id;
            g_showFocus = true;
            if (!g_running) {
                kickUiAnimation();  // starts moving-border phase when focusing Start
                InvalidateRect(g_main, nullptr, FALSE);
            }
            return;
        }
    }
    g_focusButton = BTN_NONE;
    g_showFocus = false;
    if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
}

// v4.13: 无边框全屏窗口（F11 / Alt+Enter 空闲时切换）；保存并恢复原窗口样式与位置。
static void applyWindowFullscreen(HWND hwnd, bool on) {
    if (!hwnd) return;
    if (on == g_windowFullscreen) return;
    static LONG_PTR savedStyle = 0;
    static LONG_PTR savedExStyle = 0;
    static RECT savedRect = {};
    if (on) {
        savedStyle = GetWindowLongPtrW(hwnd, GWL_STYLE);
        savedExStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (!GetWindowRect(hwnd, &savedRect)) savedRect = {0, 0, S(1270), S(820)};
        MONITORINFO mi = {sizeof(mi)};
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (!mon || !GetMonitorInfoW(mon, &mi)) {
            logLine(L"[display] 无边框全屏失败：无法获取当前显示器信息");
            return;
        }
        g_windowFullscreen = true;
        LONG_PTR style = (WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, WS_EX_APPWINDOW);
        SetWindowPos(hwnd, HWND_TOP,
                     mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        RECT cr;
        GetClientRect(hwnd, &cr);
        logf(L"[display] 进入无边框全屏: 监视器=%dx%d 客户区=%dx%d",
             mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
             cr.right - cr.left, cr.bottom - cr.top);
    } else {
        g_windowFullscreen = false;
        LONG_PTR style = (savedStyle ? savedStyle : (WS_OVERLAPPEDWINDOW)) | WS_VISIBLE;
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, savedExStyle);
        int rw = savedRect.right - savedRect.left;
        int rh = savedRect.bottom - savedRect.top;
        if (rw < 320) rw = S(1270);
        if (rh < 240) rh = S(820);
        SetWindowPos(hwnd, nullptr, savedRect.left, savedRect.top, rw, rh,
                     SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        logLine(L"[display] 退出无边框全屏，恢复窗口模式");
    }
}

static void toggleWindowFullscreen() {
    applyWindowFullscreen(g_main, !g_windowFullscreen);
    if (!g_running && g_main) InvalidateRect(g_main, nullptr, TRUE);
}

static void handleKey(WPARAM vk) {
    if (vk == VK_F11) {
        if (!g_running) toggleWindowFullscreen();
        return;
    }
    if (vk == VK_TAB) {
        cycleFocus((GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return;
    }
    if (vk == VK_RETURN) {
        if (GetKeyState(VK_MENU) & 0x8000) {
            if (!g_running) toggleWindowFullscreen();
            return;
        }
        if (g_showFocus && g_focusButton != BTN_NONE && isButtonEnabled(g_focusButton)) {
            startClickRippleCenter(g_focusButton);
            activateButton(g_focusButton);
        }
        return;
    }
    if (vk == VK_ESCAPE) {
        if (g_running) {
            stopTest();
            return;
        }
        if (g_showFocus || g_focusButton != BTN_NONE) {
            g_focusButton = BTN_NONE;
            g_showFocus = false;
            if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
        }
        return;
    }
    if (vk == VK_SPACE) {
        if (g_showFocus && g_focusButton != BTN_NONE) {
            if (isButtonEnabled(g_focusButton)) {
                startClickRippleCenter(g_focusButton);
                activateButton(g_focusButton);
            }
        } else if (g_running) {
            stopTest();
        } else {
            startTest();
        }
        if (!g_running) InvalidateRect(g_main, nullptr, FALSE);
    } else if (vk == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (isButtonEnabled(BTN_COPY)) startClickRippleCenter(BTN_COPY);
        copyLogToClipboard();
    } else if (vk == 'J') {
        toggleJointStress();
    }
}

static LRESULT CALLBACK mainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_main = hwnd;
            return 0;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                int w = LOWORD(lParam);
                int h = HIWORD(lParam);
                layoutControls(w, h);
                if (g_d3dOk && g_render) {
                    if (g_fullscreenTest) {
                        resizeSwap((UINT)std::max(1, w), (UINT)std::max(1, h));
                    } else {
                        // v4.13: 视图区尺寸直接取 layoutControls 算出的 g_renderRect，
                        // 不依赖子窗口 GetClientRect（PocketNT 等环境下可能返回异常尺寸）。
                        resizeSwap((UINT)std::max<LONG>(1, g_renderRect.right - g_renderRect.left),
                                   (UINT)std::max<LONG>(1, g_renderRect.bottom - g_renderRect.top));
                    }
                }
                if (!g_running) InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            int minW = S(960);
            int minH = S(640);
            MONITORINFO mi = {sizeof(mi)};
            if (MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) &&
                GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
                int workW = mi.rcWork.right - mi.rcWork.left;
                int workH = mi.rcWork.bottom - mi.rcWork.top;
                minW = std::min(minW, std::max(480, workW - 16));
                minH = std::min(minH, std::max(360, workH - 16));
            }
            mmi->ptMinTrackSize.x = minW;
            mmi->ptMinTrackSize.y = minH;
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 0 && h > 0 && !g_running && !g_fullscreenTest) {
                double t0 = nowSec();
                paintMain(dc, w, h);
                recordUiPaintTime((nowSec() - t0) * 1000.0);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            int id = hitButton(x, y);
            if (id != BTN_NONE && !isButtonEnabled(id)) id = BTN_NONE;
            if (id != g_hotButton) {
                g_hotButton = id;
                kickUiAnimation();
            }
            {
                POINT pt = {x, y};
                bool hotJ = !g_running && PtInRect(&g_taskJointToggleRect, pt) != FALSE;
                if (hotJ != g_hotJoint) {
                    g_hotJoint = hotJ;
                    kickUiAnimation();
                }
            }
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            g_trackingMouse = false;
            g_hotJoint = false;
            if (g_hotButton != BTN_NONE) {
                g_hotButton = BTN_NONE;
                kickUiAnimation();
            }
            return 0;
        case WM_LBUTTONDOWN: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            if (g_showFocus || g_focusButton != BTN_NONE) {
                g_focusButton = BTN_NONE;
                g_showFocus = false;
                if (!g_running) InvalidateRect(hwnd, nullptr, FALSE);
            }
            {
                POINT pt = {x, y};
                if (PtInRect(&g_taskJointToggleRect, pt) && !g_running) {
                    toggleJointStress();
                    return 0;
                }
            }
            int id = hitButton(x, y);
            if (id != BTN_NONE && isButtonEnabled(id)) {
                g_pressedButton = id;
                g_hotButton = id;
                SetFocus(hwnd);
                SetCapture(hwnd);
                startClickRippleAt(id, x, y);
                kickUiAnimation();
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            int was = g_pressedButton;
            if (was != BTN_NONE) {
                ReleaseCapture();
                g_pressedButton = BTN_NONE;
                int id = hitButton(x, y);
                if (id == was && isButtonEnabled(id)) activateButton(id);
                kickUiAnimation();
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt = {(short)LOWORD(lParam), (short)HIWORD(lParam)};
            ScreenToClient(hwnd, &pt);
            if (!PtInRect(&g_logCard, pt)) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int maxScroll = std::max(0, g_logContentH - g_logViewH);
            int step = S(44) * delta / WHEEL_DELTA;
            g_logScroll -= step;
            if (g_logScroll < 0) g_logScroll = 0;
            if (g_logScroll > maxScroll) g_logScroll = maxScroll;
            g_logFollow = (g_logScroll >= maxScroll);
            if (!g_running) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                int id = hitButton(pt.x, pt.y);
                if ((id != BTN_NONE && isButtonEnabled(id)) ||
                    (!g_running && PtInRect(&g_taskJointToggleRect, pt))) {
                    SetCursor(g_cursorHand);
                    return TRUE;
                }
            }
            break;
        case WM_KEYDOWN:
            handleKey(wParam);
            return 0;
        case WM_TIMER:
            if (wParam == 1) {
                if (GetTickCount64() >= g_toastUntil) {
                    if (!g_toastText.empty()) {
                        g_toastText.clear();
                        if (!g_running) InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    KillTimer(hwnd, 1);
                }
            } else if (wParam == 2) {
                uiAnimTick();
            } else if (wParam == 3) {
                // v4.4: static copy-confirmation hold finished (reduced motion / slow paint).
                g_copyOkStartMs = 0;
                g_copyStaticHold = false;
                KillTimer(hwnd, 3);
                if (!g_running) InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_ACTIVATE:
            // Resume FeelCurve border phase from its paused angle when the window is foreground again.
            if (LOWORD(wParam) != WA_INACTIVE && !g_running &&
                (movingBorderActive() || g_copyOkStartMs || !g_toastText.empty())) {
                kickUiAnimation();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_SETTINGCHANGE: {
            BOOL animOn = TRUE;
            if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animOn, 0)) {
                bool enabled = animOn != FALSE;
                if (enabled != g_animationsEnabled) {
                    g_animationsEnabled = enabled;
                    kickUiAnimation();
                }
            }
            return 0;
        }
        case WM_DPICHANGED: {
            g_scale = (float)HIWORD(wParam) / 96.0f;
            recreateFonts();
            RECT* suggested = (RECT*)lParam;
            if (suggested) {
                SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            RECT crc;
            GetClientRect(hwnd, &crc);
            layoutControls(crc.right - crc.left, crc.bottom - crc.top);
            if (g_d3dOk && g_render) {
                if (g_fullscreenTest) {
                    resizeSwap((UINT)std::max<LONG>(1, crc.right - crc.left),
                               (UINT)std::max<LONG>(1, crc.bottom - crc.top));
                } else {
                    resizeSwap((UINT)std::max<LONG>(1, g_renderRect.right - g_renderRect.left),
                               (UINT)std::max<LONG>(1, g_renderRect.bottom - g_renderRect.top));
                }
            }
            if (!g_running) {
                InvalidateRect(hwnd, nullptr, TRUE);
                InvalidateRect(g_render, nullptr, FALSE);
            }
            return 0;
        }
        case WM_DESTROY:
            stopCpuStressWorkers();
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 2);
            KillTimer(hwnd, 3);
            g_uiAnimTimerOn = false;
            g_copyOkStartMs = 0;
            g_copyStaticHold = false;
            if (g_paintBackBmp) {
                DeleteObject(g_paintBackBmp);
                g_paintBackBmp = nullptr;
                g_paintBackW = 0;
                g_paintBackH = 0;
            }
            g_running = false;
            cleanupD3D();
            closeLogFile();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK renderWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            if (!g_running) {
                RECT rc;
                GetClientRect(hwnd, &rc);
                if (rc.right > rc.left && rc.bottom > rc.top) paintRenderIdle(dc, rc);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEWHEEL:
            if (g_main) return SendMessageW(g_main, WM_MOUSEWHEEL, wParam, lParam);
            break;
        case WM_KEYDOWN:
            handleKey(wParam);
            return 0;
        case WM_LBUTTONDOWN:
            if (g_main) SetFocus(g_main);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    // Per-monitor DPI awareness v2 when available (Windows 10 1703+), with a legacy fallback.
    bool dpiSet = false;
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        typedef BOOL(WINAPI* SetProcessDpiAwarenessContextFn)(HANDLE);
        auto setDpiCtx = (SetProcessDpiAwarenessContextFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (setDpiCtx) dpiSet = setDpiCtx((HANDLE)(intptr_t)-4) != FALSE;
    }
    if (!dpiSet) SetProcessDPIAware();
    initGdiplus();
    QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&g_qpcStart);
    g_inst = hInstance;
    g_cursorHand = LoadCursorW(nullptr, IDC_HAND);

    HDC screenDc = GetDC(nullptr);
    if (screenDc) {
        int dpi = GetDeviceCaps(screenDc, LOGPIXELSX);
        if (dpi > 0) g_scale = (float)dpi / 96.0f;
        ReleaseDC(nullptr, screenDc);
    }
    if (g_scale < 1.0f) g_scale = 1.0f;
    if (g_scale > 3.0f) g_scale = 3.0f;
    BOOL animOn = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animOn, 0)) {
        g_animationsEnabled = animOn != FALSE;
    }
    recreateFonts();

    HICON iconBig = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                       GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON iconSmall = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                         GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);

    WNDCLASSW wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = mainWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = iconBig;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kMainClass;
    if (!RegisterClassW(&wc)) return 1;

    WNDCLASSW rwc = {};
    rwc.style = CS_HREDRAW | CS_VREDRAW;
    rwc.lpfnWndProc = renderWndProc;
    rwc.hInstance = hInstance;
    rwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    rwc.hbrBackground = nullptr;
    rwc.lpszClassName = kRenderClass;
    if (!RegisterClassW(&rwc)) return 1;

    RECT work = {0, 0, 1280, 820};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int workW = work.right - work.left;
    int workH = work.bottom - work.top;
    int winW = std::min(S(1270), (int)(workW * 0.94));
    int winH = std::min(S(820), (int)(workH * 0.94));
    if (winW < S(900)) winW = std::min(S(900), workW);
    if (winH < S(580)) winH = std::min(S(580), workH);

    g_main = CreateWindowExW(0, kMainClass, L"A825 GPU 渲染自测 v4.16",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                             work.left + (workW - winW) / 2,
                             work.top + (workH - winH) / 2,
                             winW, winH, nullptr, nullptr, hInstance, nullptr);
    if (!g_main) return 1;
    if (iconSmall) SendMessageW(g_main, WM_SETICON, ICON_SMALL, (LPARAM)iconSmall);
    if (iconBig) SendMessageW(g_main, WM_SETICON, ICON_BIG, (LPARAM)iconBig);

    // 深色标题栏（系统支持时启用，不支持则忽略）
    typedef HRESULT(WINAPI* DwmSetWindowAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        auto setAttr = (DwmSetWindowAttributeFn)GetProcAddress(dwm, "DwmSetWindowAttribute");
        if (setAttr) {
            BOOL dark = TRUE;
            if (FAILED(setAttr(g_main, 20, &dark, sizeof(dark)))) setAttr(g_main, 19, &dark, sizeof(dark));
        }
        FreeLibrary(dwm);
    }

    // v4.13: 启动即进入无边框全屏（F11 / Alt+Enter 在空闲时切换回窗口模式）。
    applyWindowFullscreen(g_main, true);

    g_render = CreateWindowExW(0, kRenderClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                               0, 0, 10, 10, g_main, nullptr, g_inst, nullptr);

    if (g_logFile == INVALID_HANDLE_VALUE) openLogFile();

    logLine(L"A825 GPU 渲染自测 v4.16 (Windows ARM64 / D3D11)");
    logLine(L"[ui] v4.8 界面再设计：单面板仪器台 · 满幅遥测栏（主 FPS + 3 列副读数）· 扁平 5×3 任务矩阵 · 主次按钮层级 · 发丝线分区");
    logLine(L"[ui] v4.9 信息面板再设计：遥测读数表（标签/右对齐数值/单位列）· 带坐标帧率记录图 · 底部传输栏（开始/停止同位切换）· 测量区与日志连续排布");
    logLine(L"[ui] v4.10 任务序列再设计：三阶段程序带（基础/压力/场景）· 双行步骤单元（名称+状态+时长）· 阶段时长汇总");
    logLine(L"[ui] v4.11 软仪器台再设计：悬浮圆角卡片壳体 · 圆角阶段泳道与双行步骤芯片 · 圆角遥测/图表/状态/日志内嵌卡片 · 胶囊按钮与圆角视口");
    logLine(L"[ui] v4.12 诊断日志增强：自动归并驱动约束日志与 KGSL 频率采样（不改变 v4.11 界面布局）");
    logLine(L"[ui] v4.13 全屏渲染：启动无边框全屏；测试时 3D 画面独占整屏、按原生像素渲染（取消 960×540 上限），结束后恢复仪表盘");
    logLine(L"[ui] v4.14 CPU 占用采样：每秒 [cpu] 记录进程/主线程 CPU ms/s 与系统 CPU%，不改变测试任务与全屏渲染");
    logLine(L"[ui] v4.15 CPU+GPU 联合压力：任务序列卡标题右侧可切换「联合压力 开/关」（或按 J），开始测试时启动低于正常优先级的 CPU 压力线程与 GPU 并行；默认关");
    logLine(L"[ui] v4.16 全屏帧数 HUD + 高负载重载场景：测试期全屏左上角实时显示 FPS/帧数/当前任务（每秒刷新，开销不计入帧耗时）；6 个移植场景升级为光追/海岸/分形/星云/行星/霓虹极限重载（更高步数/体积云/软阴影/反射 + 霓虹 1.25× 超采样），参考安兔兔 GPU 跑分重载思路");
    if (g_scale >= 2.0f) {
        logLine(L"[ui] 高 DPI 绘制快速路径：GDI 圆角矩形 + 增量日志布局缓存 + 复用后备缓冲");
    } else {
        logLine(L"[ui] 标准 DPI 绘制路径：GDI+ 抗锯齿圆角 + 增量日志布局缓存 + 复用后备缓冲");
    }
    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);
    const wchar_t* arch = L"unknown";
    if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) arch = L"ARM64";
    else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) arch = L"x64";
    else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) arch = L"x86";
    else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM) arch = L"ARM32";
    logf(L"[sys] 原生架构=%s (code 0x%X) 页面大小=%lu", arch, (unsigned)si.wProcessorArchitecture,
         (unsigned long)si.dwPageSize);

    typedef LONG(WINAPI* RtlGetVersionFn)(OSVERSIONINFOW*);
    RtlGetVersionFn rtlGetVersion = (RtlGetVersionFn)GetProcAddress(
            GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (rtlGetVersion) {
        OSVERSIONINFOW osvi = {};
        osvi.dwOSVersionInfoSize = sizeof(osvi);
        if (rtlGetVersion(&osvi) == 0) {
            logf(L"[sys] Windows %lu.%lu build %lu", osvi.dwMajorVersion, osvi.dwMinorVersion, osvi.dwBuildNumber);
        }
    }
    logf(L"[sys] 日志文件=%s", g_logFile != INVALID_HANDLE_VALUE ? g_logPath.c_str() : L"(创建失败，仅界面显示)");
    cpuSamplerInit();
    {
        MONITORINFO mi = {sizeof(mi)};
        HMONITOR mon = MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST);
        RECT cr;
        GetClientRect(g_main, &cr);
        if (mon && GetMonitorInfoW(mon, &mi)) {
            logf(L"[display] 无边框全屏=%s 监视器=%dx%d 工作区=%dx%d@(%d,%d) 客户区=%dx%d DPI缩放=%.2f",
                 g_windowFullscreen ? L"是" : L"否",
                 mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                 mi.rcWork.right - mi.rcWork.left, mi.rcWork.bottom - mi.rcWork.top,
                 mi.rcWork.left, mi.rcWork.top,
                 cr.right - cr.left, cr.bottom - cr.top, g_scale);
        }
    }

    RECT rc;
    GetClientRect(g_main, &rc);
    layoutControls(rc.right - rc.left, rc.bottom - rc.top);
    ShowWindow(g_main, nCmdShow);
    UpdateWindow(g_main);

    if (initD3D(g_render)) {
        if (g_render && g_renderRect.right > g_renderRect.left && g_renderRect.bottom > g_renderRect.top) {
            resizeSwap((UINT)(g_renderRect.right - g_renderRect.left),
                       (UINT)(g_renderRect.bottom - g_renderRect.top));
        }
        logLine(L"[d3d] 初始化完成 ✓ 可点击「开始测试」");
        updateHeader(L"就绪 · 点击「开始测试」");
    } else {
        logLine(L"[d3d] 初始化失败 ✗ 无法运行 GPU 自测（见上方错误）");
        updateHeader(L"初始化失败 · 查看运行日志");
    }
    ingestDriverLogs(L"启动/D3D 初始化后");
    sampleKgslClock(L"启动");
    InvalidateRect(g_main, nullptr, FALSE);
    InvalidateRect(g_render, nullptr, FALSE);

    bool loop = true;
    while (loop) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { loop = false; break; }
            // v4.3：运行期丢弃排队的 WM_PAINT（含父窗口与预览子窗口），
            // 避免任何残留失效在帧间触发整窗 GDI+ 重绘阻塞渲染循环；
            // 任务边界的界面刷新由 beginTask() 里的 paintMainWindowNow() 同步完成。
            if (msg.message == WM_PAINT && g_running) {
                if (msg.hwnd == g_main || msg.hwnd == g_render) ValidateRect(msg.hwnd, nullptr);
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!loop) break;
        if (g_running) {
            renderFrame();
        } else {
            WaitMessage();
        }
    }

    cleanupD3D();
    closeLogFile();
    if (g_fontTitle) DeleteObject(g_fontTitle);
    if (g_fontSubtitle) DeleteObject(g_fontSubtitle);
    if (g_fontCardTitle) DeleteObject(g_fontCardTitle);
    if (g_fontStatLabel) DeleteObject(g_fontStatLabel);
    if (g_fontStatValue) DeleteObject(g_fontStatValue);
    if (g_fontButton) DeleteObject(g_fontButton);
    if (g_fontSmall) DeleteObject(g_fontSmall);
    if (g_fontMono) DeleteObject(g_fontMono);
    if (g_fontIdleTitle) DeleteObject(g_fontIdleTitle);
    if (g_fontMetric) DeleteObject(g_fontMetric);
    if (g_fontMetricSmall) DeleteObject(g_fontMetricSmall);
    if (g_fontTaskName) DeleteObject(g_fontTaskName);
    if (g_fontMicroUI) DeleteObject(g_fontMicroUI);
    if (g_fontMicroMono) DeleteObject(g_fontMicroMono);
    if (g_gdiplusToken) { Gdiplus::GdiplusShutdown(g_gdiplusToken); g_gdiplusToken = 0; }
    return 0;
}
