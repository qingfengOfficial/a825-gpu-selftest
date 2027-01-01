#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <shellapi.h>
#include <gdiplus.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "resource.h"
#include "shaders_vs.h"
#include "shaders_ps.h"
#include "shaders_ps_copy.h"

#ifndef PROCESSOR_ARCHITECTURE_ARM64
#define PROCESSOR_ARCHITECTURE_ARM64 12
#endif

static const wchar_t* kMainClass = L"A825GpuSelfTestMain";
static const wchar_t* kRenderClass = L"A825RenderChild";

// ---------------- Theme ----------------
static const COLORREF C_BG = RGB(9, 13, 19);
static const COLORREF C_CARD = RGB(15, 22, 31);
static const COLORREF C_CARD_BORDER = RGB(27, 39, 54);
static const COLORREF C_TILE = RGB(11, 17, 25);
static const COLORREF C_TILE_BORDER = RGB(24, 35, 49);
static const COLORREF C_TEXT = RGB(232, 239, 248);
static const COLORREF C_MUTED = RGB(136, 152, 173);
static const COLORREF C_DIM = RGB(124, 141, 166);
static const COLORREF C_ACCENT = RGB(31, 111, 235);
static const COLORREF C_ACCENT_HOT = RGB(26, 102, 217);
static const COLORREF C_ACCENT_PRESS = RGB(23, 92, 204);
static const COLORREF C_GREEN = RGB(63, 185, 80);
static const COLORREF C_RED = RGB(248, 81, 73);
static const COLORREF C_AMBER = RGB(210, 153, 34);
static const COLORREF C_BLUE = RGB(88, 166, 255);
static const COLORREF C_LOG_NORMAL = RGB(178, 194, 214);
static const COLORREF C_LOG_ERROR = RGB(255, 123, 114);
static const COLORREF C_LOG_STAT = RGB(121, 192, 255);
static const COLORREF C_LOG_STAGE = RGB(210, 168, 255);
static const COLORREF C_LOG_OK = RGB(126, 231, 135);
static const COLORREF C_LOG_WARN = RGB(227, 179, 65);
static const COLORREF C_HAIRLINE = RGB(23, 34, 48);

static ULONG_PTR g_gdiplusToken = 0;

enum ButtonId : int {
    BTN_NONE = 0,
    BTN_START = 1,
    BTN_STOP = 2,
    BTN_COPY = 3,
    BTN_OPEN = 4
};

struct FrameCB {
    float time;
    float iterations;
    float resX;
    float resY;
};
static_assert(sizeof(FrameCB) == 16, "FrameCB must be 16 bytes");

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
static HFONT g_fontHero = nullptr;
static HFONT g_fontMetric = nullptr;

static HCURSOR g_cursorHand = nullptr;
static float g_scale = 1.0f;

static RECT g_canvasCard = {};
static RECT g_renderRect = {};
static RECT g_statsCard = {};
static RECT g_rectStart = {};
static RECT g_rectStop = {};
static RECT g_rectCopy = {};
static RECT g_rectOpen = {};
static RECT g_statusRect = {};
static RECT g_logCard = {};
static RECT g_logBodyRect = {};

static int g_hotButton = BTN_NONE;
static int g_pressedButton = BTN_NONE;
static int g_focusButton = BTN_NONE;
static bool g_showFocus = false;
static bool g_trackingMouse = false;
static int g_logScroll = 0;
static int g_logContentH = 0;
static int g_logViewH = 0;
static bool g_logFollow = true;
static std::wstring g_statusText = L"正在初始化…";
static std::wstring g_toastText;
static ULONGLONG g_toastUntil = 0;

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
static ID3D11Buffer* g_cb = nullptr;

static bool g_d3dOk = false;
static bool g_running = false;
static UINT g_backW = 0;
static UINT g_backH = 0;
static UINT g_renderW = 0;
static UINT g_renderH = 0;
static int g_iterations = 12;
static int g_stage = 0;
static const UINT kMaxRenderW = 960;
static const UINT kMaxRenderH = 540;
static D3D_FEATURE_LEVEL g_featureLevel = (D3D_FEATURE_LEVEL)0;
static std::wstring g_adapterDesc = L"(未初始化)";
static std::wstring g_driverType = L"-";
static std::wstring g_logDir;
static std::wstring g_logPath;
static HANDLE g_logFile = INVALID_HANDLE_VALUE;
static std::wstring g_allLog;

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
    if (g_main) InvalidateRect(g_main, nullptr, FALSE);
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
    if (g_main) InvalidateRect(g_main, nullptr, FALSE);
}

static void showToast(const std::wstring& text) {
    g_toastText = text;
    g_toastUntil = GetTickCount64() + 1800;
    if (g_main) {
        SetTimer(g_main, 1, 1800, nullptr);
        InvalidateRect(g_main, nullptr, FALSE);
    }
}

// ---------------- D3D11 ----------------
static void releaseOffscreen() {
    if (g_offSrv) { g_offSrv->Release(); g_offSrv = nullptr; }
    if (g_offRtv) { g_offRtv->Release(); g_offRtv = nullptr; }
    if (g_offTex) { g_offTex->Release(); g_offTex = nullptr; }
}

static void cleanupD3D() {
    g_d3dOk = false;
    if (g_context) g_context->ClearState();
    releaseOffscreen();
    if (g_cb) { g_cb->Release(); g_cb = nullptr; }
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
    return hr;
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
    double scale = std::min(1.0, std::min((double)kMaxRenderW / (double)bw,
                                          (double)kMaxRenderH / (double)bh));
    g_renderW = std::max<UINT>(1, (UINT)(bw * scale));
    g_renderH = std::max<UINT>(1, (UINT)(bh * scale));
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

    hr = createRenderTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] CreateRenderTargetView 失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }
    hr = createOffscreenTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] 创建离屏渲染目标失败: %s", formatHr(hr).c_str());
        cleanupD3D();
        return false;
    }

    logf(L"[d3d] Shader 字节码: VS=%zu bytes PS=%zu bytes PSCopy=%zu bytes, 迭代=%d",
         sizeof(g_VSShader), sizeof(g_PSShader), sizeof(g_PSCopyShader), g_iterations);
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
}

static void startTest() {
    if (g_running) return;
    if (!g_d3dOk) {
        logLine(L"[app] D3D11 未初始化成功，无法开始测试（详见上方错误）");
        updateHeader(L"初始化失败 · 查看运行日志");
        return;
    }
    resetStats();
    g_running = true;
    if (g_showFocus && g_focusButton == BTN_START) g_focusButton = BTN_STOP;
    g_stage = 0;
    logLine(L"=== 开始 GPU 渲染自测 (v1.6) ===");
    logf(L"[config] 迭代=%d 渲染区=%ux%u 输出=%ux%u 同步=Present(0,0) 渲染目标=BGRA8",
         g_iterations, g_renderW, g_renderH, g_backW, g_backH);
    logLine(L"[stage] 1/2 将先做清屏 + Present(0,0) 检查，再做分形 shader 渲染");
    flushLogFile();
    updateHeader(L"运行中 · 阶段 1/2 清屏检查");
}

static void stopTest() {
    if (!g_running) return;
    g_running = false;
    if (g_showFocus && g_focusButton == BTN_STOP) g_focusButton = BTN_START;
    g_pressedButton = BTN_NONE;
    double dur = nowSec() - g_testStart;
    if (g_totalFrames > 0 && dur > 0) {
        double avg = g_totalSumMs / (double)g_totalFrames;
        double fps = (double)g_totalFrames / dur;
        logf(L"[summary] 帧数=%llu 时长=%.2fs 平均FPS=%.2f 平均帧耗时=%.2f ms 最小=%.2f ms 最大=%.2f ms",
             (unsigned long long)g_totalFrames, dur, fps, avg, g_totalMinMs, g_totalMaxMs);
        g_statFps = fps;
        g_statAvgMs = avg;
        g_statMaxMs = g_totalMaxMs;
        g_statFrames = g_frames;
    } else {
        logLine(L"[summary] 未记录到有效帧");
        g_statFrames = g_frames;
    }
    flushLogFile();
    updateHeader(L"已停止 · 可重新开始测试");
    if (g_render) InvalidateRect(g_render, nullptr, FALSE);
}

static void handleDeviceLost(HRESULT hr) {
    logf(L"[error] Present 失败: %s", formatHr(hr).c_str());
    if (g_device) {
        HRESULT reason = g_device->GetDeviceRemovedReason();
        logf(L"[error] GetDeviceRemovedReason=%s", formatHr(reason).c_str());
    }
    stopTest();
    g_d3dOk = false;
    updateHeader(L"设备错误/丢失 · 请重启应用");
    if (g_render) InvalidateRect(g_render, nullptr, FALSE);
}

static void renderFrame() {
    if (!g_d3dOk || !g_running || !g_device || !g_context || !g_swap || !g_rtv ||
        !g_offRtv || !g_offSrv || !g_psCopy || !g_samp) return;
    if (g_renderW == 0 || g_renderH == 0) return;

    const float clearColor[4] = {0.04f, 0.05f, 0.08f, 1.0f};

    if (g_stage == 0) {
        logLine(L"[stage] 1/2 清屏并调用 Present(0,0)…");
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_context->ClearRenderTargetView(g_rtv, clearColor);
        logLine(L"[stage] 清屏已提交，等待 Present(0,0) 返回…");
        HRESULT phr = g_swap->Present(0, 0);
        logf(L"[stage] 1/2 Present 返回: %s", formatHr(phr).c_str());
        if (phr == DXGI_ERROR_DEVICE_REMOVED || phr == DXGI_ERROR_DEVICE_RESET) {
            handleDeviceLost(phr);
            return;
        }
        if (FAILED(phr)) {
            logf(L"[error] Present(0,0) 失败: %s", formatHr(phr).c_str());
            stopTest();
            return;
        }
        g_stage = 1;
        logLine(L"[stage] 2/2 开始分形 shader 渲染（渲染区上限 960x540）");
        updateHeader(L"运行中 · 分形 shader 渲染");
        return;
    }

    double now = nowSec();
    bool firstFrame = (g_frames == 0);
    if (firstFrame) {
        g_testStart = now;
        g_windowStart = now;
        g_prevFrameTime = now;
        g_havePrev = true;
    } else if (!g_havePrev) {
        // 刚发生窗口 resize：不把 resize 间隔算成帧耗时。
        g_prevFrameTime = now;
        g_havePrev = true;
    } else {
        double ms = (now - g_prevFrameTime) * 1000.0;
        g_prevFrameTime = now;
        if (ms < 0) ms = 0;
        g_windowFrames++;
        g_totalFrames++;
        g_windowSumMs += ms;
        g_totalSumMs += ms;
        if (ms < g_windowMinMs) g_windowMinMs = ms;
        if (ms > g_windowMaxMs) g_windowMaxMs = ms;
        if (ms < g_totalMinMs) g_totalMinMs = ms;
        if (ms > g_totalMaxMs) g_totalMaxMs = ms;
    }
    g_frames++;

    double elapsed = now - g_testStart;
    FrameCB cbData;
    cbData.time = (float)elapsed;
    cbData.iterations = (float)g_iterations;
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
    g_context->PSSetShader(g_ps, nullptr, 0);
    g_context->PSSetConstantBuffers(0, 1, &g_cb);
    if (firstFrame) logLine(L"[stage] 2/2 首帧: 提交离屏分形 Draw(3)…");
    double frameStart = nowSec();
    g_context->Draw(3, 0);
    if (firstFrame) logLine(L"[stage] 2/2 首帧: 离屏 Draw 已提交，提交全屏拷贝…");

    // 将离屏分形结果拉伸铺满整个窗口交换链，解决小视口只占左上角的问题。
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
    if (firstFrame) logLine(L"[stage] 2/2 首帧: 离屏 Draw 与全屏拷贝已提交，调用 Present(0,0)…");

    HRESULT hr = g_swap->Present(0, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        handleDeviceLost(hr);
        return;
    }
    if (FAILED(hr)) {
        logf(L"[error] Present 失败: %s", formatHr(hr).c_str());
        stopTest();
        return;
    }

    double after = nowSec();
    if (firstFrame) {
        logf(L"[stage] 2/2 首帧完成: Present=%s 首帧总耗时=%.2f ms (含首次管线编译)",
             formatHr(hr).c_str(), (after - frameStart) * 1000.0);
        // 首帧含管线编译，已单独报告；从首帧结束起算后续帧间隔，避免污染第一秒 max。
        g_prevFrameTime = after;
    }
    if (g_windowFrames > 0 && (after - g_windowStart) >= 1.0) {
        double winSec = after - g_windowStart;
        double fps = (double)g_windowFrames / winSec;
        double avg = g_windowSumMs / (double)g_windowFrames;
        logf(L"[stat] t=%.1fs fps=%.1f avg=%.2fms min=%.2fms max=%.2fms frames=%llu iter=%d res=%ux%u out=%ux%u",
             after - g_testStart, fps, avg, g_windowMinMs, g_windowMaxMs,
             (unsigned long long)g_windowFrames, g_iterations, g_renderW, g_renderH, g_backW, g_backH);
        g_statFps = fps;
        g_statAvgMs = avg;
        g_statMaxMs = g_windowMaxMs;
        g_statFrames = g_frames;
        if (g_fpsHistCount < kFpsHistMax) {
            g_fpsHist[g_fpsHistCount++] = (float)fps;
        } else {
            memmove(g_fpsHist, g_fpsHist + 1, sizeof(float) * (kFpsHistMax - 1));
            g_fpsHist[kFpsHistMax - 1] = (float)fps;
        }
        InvalidateRect(g_main, nullptr, FALSE);
        g_windowStart = after;
        g_windowFrames = 0;
        g_windowSumMs = 0;
        g_windowMinMs = 1e9;
        g_windowMaxMs = 0;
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
    if (g_fontHero) DeleteObject(g_fontHero);
    if (g_fontMetric) DeleteObject(g_fontMetric);
    g_fontTitle = make(S(27), 600, L"Microsoft YaHei UI");
    g_fontSubtitle = make(S(13), 400, L"Microsoft YaHei UI");
    g_fontCardTitle = make(S(14), 600, L"Microsoft YaHei UI");
    g_fontStatLabel = make(S(11), 400, L"Microsoft YaHei UI");
    // Monospace bold values keep digits tabular, so live FPS / ms readings do not jitter.
    g_fontStatValue = make(S(24), 700, L"Consolas");
    g_fontButton = make(S(14), 600, L"Microsoft YaHei UI");
    g_fontSmall = make(S(12), 400, L"Microsoft YaHei UI");
    g_fontMono = make(S(12), 400, L"Consolas");
    g_fontIdleTitle = make(S(16), 600, L"Microsoft YaHei UI");
    g_fontHero = make(S(38), 700, L"Consolas");
    g_fontMetric = make(S(17), 700, L"Consolas");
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

// Antialiased rounded rectangle through GDI+; GDI RoundRect is aliased at 1x scale.
static void fillRound(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border) {
    if (r.right <= r.left || r.bottom <= r.top) return;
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

static void strokeRound(HDC dc, const RECT& r, int radius, COLORREF color, float width) {
    if (r.right <= r.left || r.bottom <= r.top) return;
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
    if (PtInRect(&g_rectStart, pt)) return BTN_START;
    if (PtInRect(&g_rectStop, pt)) return BTN_STOP;
    if (PtInRect(&g_rectCopy, pt)) return BTN_COPY;
    if (PtInRect(&g_rectOpen, pt)) return BTN_OPEN;
    return BTN_NONE;
}

static void drawButton(HDC dc, const RECT& r, const wchar_t* text, int id, bool primary, bool quiet = false) {
    bool enabled = isButtonEnabled(id);
    bool hot = enabled && g_hotButton == id;
    bool pressed = enabled && g_pressedButton == id;
    COLORREF fill, border, fg;
    if (!enabled) {
        if (quiet) {
            fill = C_BG;
            border = C_BG;
            fg = RGB(82, 96, 116);
        } else {
            fill = RGB(16, 23, 32);
            border = RGB(26, 36, 49);
            fg = RGB(104, 122, 146);
        }
    } else if (primary) {
        fill = pressed ? C_ACCENT_PRESS : (hot ? C_ACCENT_HOT : C_ACCENT);
        border = fill;
        fg = RGB(255, 255, 255);
    } else if (id == BTN_STOP) {
        fill = pressed ? RGB(58, 29, 33) : (hot ? RGB(48, 25, 28) : RGB(35, 20, 23));
        border = g_running ? RGB(122, 48, 52) : RGB(42, 54, 69);
        fg = g_running ? RGB(255, 156, 148) : C_TEXT;
    } else if (quiet) {
        if (pressed) {
            fill = RGB(13, 21, 32);
            border = RGB(38, 55, 78);
            fg = C_TEXT;
        } else if (hot) {
            fill = RGB(19, 30, 44);
            border = RGB(42, 61, 85);
            fg = C_TEXT;
        } else {
            fill = C_BG;
            border = C_BG;
            fg = RGB(154, 170, 191);
        }
    } else {
        fill = pressed ? RGB(20, 30, 42) : (hot ? RGB(24, 36, 50) : RGB(16, 24, 34));
        border = hot ? RGB(58, 78, 102) : RGB(35, 48, 64);
        fg = C_TEXT;
    }
    fillRound(dc, r, S(10), fill, border);

    // Keyboard focus ring: visible only when the user navigates with Tab.
    if (enabled && g_showFocus && g_focusButton == id) {
        int grow = S(3);
        RECT ring = {r.left - grow, r.top - grow, r.right + grow, r.bottom + grow};
        strokeRound(dc, ring, S(12), RGB(230, 240, 250), (float)std::max(1, S(2)));
    }

    // Center icon + label together.
    HGDIOBJ oldF = SelectObject(dc, g_fontButton);
    SIZE ts = {};
    GetTextExtentPoint32W(dc, text, (int)wcslen(text), &ts);
    SelectObject(dc, oldF);
    int iconW = S(14);
    int gap = S(8);
    int totalW = iconW + gap + ts.cx;
    int startX = r.left + ((r.right - r.left) - totalW) / 2;
    int cy = (r.top + r.bottom) / 2;
    int ix = startX;
    HPEN iconPen = CreatePen(PS_SOLID, std::max(1, S(2)), fg);
    HBRUSH iconBrush = CreateSolidBrush(fg);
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

    RECT tr = {startX + iconW + gap, r.top, r.right - S(8), r.bottom};
    drawTextIn(dc, text, tr, fg, g_fontButton, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static COLORREF statusColor() {
    if (g_statusText.find(L"错误") != std::wstring::npos ||
        g_statusText.find(L"丢失") != std::wstring::npos ||
        g_statusText.find(L"失败") != std::wstring::npos) return C_RED;
    if (g_statusText.find(L"运行中") != std::wstring::npos) return C_GREEN;
    if (g_statusText.find(L"停止") != std::wstring::npos) return C_AMBER;
    return C_BLUE;
}

static void paintFpsSparkline(HDC dc, const RECT& plot) {
    int baseH = std::max(1, S(1));
    fillHairline(dc, plot.left, plot.bottom - baseH, plot.right, plot.bottom, RGB(25, 37, 52));
    if (plot.bottom - plot.top < S(8)) return;
    if (g_fpsHistCount < 2) {
        RECT hint = {plot.left, plot.top, plot.right, plot.bottom - baseH};
        drawTextIn(dc, L"开始测试后显示帧率走势", hint, C_DIM, g_fontStatLabel,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    float maxV = 0.01f;
    for (int i = 0; i < g_fpsHistCount; ++i) maxV = std::max(maxV, g_fpsHist[i]);
    float maxScale = maxV * 1.15f;
    float x0 = (float)plot.left;
    float x1 = (float)(plot.right - S(2));
    float top = (float)(plot.top + S(2));
    float bottom = (float)(plot.bottom - S(5));
    Gdiplus::PointF pts[kFpsHistMax];
    for (int i = 0; i < g_fpsHistCount; ++i) {
        float x = x0 + (x1 - x0) * (float)i / (float)(kFpsHistMax - 1);
        float y = bottom - (bottom - top) * (g_fpsHist[i] / maxScale);
        if (y < top) y = top;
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
                                      Gdiplus::Color(10, 88, 166, 255), Gdiplus::Color(66, 88, 166, 255));
    g.FillPolygon(&area, poly, g_fpsHistCount + 2);
    Gdiplus::Pen pen(Gdiplus::Color(255, 121, 192, 255), std::max(1.0f, S(2) * 0.75f));
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawLines(&pen, pts, g_fpsHistCount);
    float r = std::max(2.0f, S(3) * 0.75f);
    Gdiplus::SolidBrush dot(Gdiplus::Color(255, 238, 247, 255));
    g.FillEllipse(&dot, pts[g_fpsHistCount - 1].X - r, pts[g_fpsHistCount - 1].Y - r, r * 2, r * 2);
}

static void paintStatsCard(HDC dc) {
    fillRound(dc, g_statsCard, S(14), C_CARD, C_CARD_BORDER);
    int pad = S(14);
    int left = g_statsCard.left + pad;
    int right = g_statsCard.right - pad;
    RECT titleR = {left, g_statsCard.top + S(8), right, g_statsCard.top + S(33)};
    drawTextIn(dc, L"实时性能", titleR, C_TEXT, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Live indicator drawn as a vector dot (no font-dependent bullet glyph).
    std::wstring mark = g_running ? L"实时采样" : L"等待开始";
    SIZE ms = {};
    HGDIOBJ oldFM = SelectObject(dc, g_fontSmall);
    GetTextExtentPoint32W(dc, mark.c_str(), (int)mark.size(), &ms);
    SelectObject(dc, oldFM);
    RECT markR = {right - ms.cx, g_statsCard.top + S(9), right, g_statsCard.top + S(32)};
    drawTextIn(dc, mark, markR, g_running ? C_GREEN : C_MUTED, g_fontSmall,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    int dotD = S(6);
    int dotX = right - ms.cx - S(6) - dotD;
    int dotY = (g_statsCard.top + S(9) + g_statsCard.top + S(32)) / 2 - dotD / 2;
    HBRUSH dotBrush = CreateSolidBrush(g_running ? C_GREEN : C_DIM);
    HGDIOBJ oldDot = SelectObject(dc, dotBrush);
    HGDIOBJ oldDotPen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, dotX, dotY, dotX + dotD, dotY + dotD);
    SelectObject(dc, oldDotPen);
    SelectObject(dc, oldDot);
    DeleteObject(dotBrush);

    wchar_t b1[32], b2[32], b3[32], b4[32];
    swprintf_s(b1, L"%.1f", g_statFps);
    swprintf_s(b2, L"%.2f", g_statAvgMs);
    swprintf_s(b3, L"%.2f", g_statMaxMs);
    swprintf_s(b4, L"%llu", (unsigned long long)g_statFrames);

    bool rich = (g_statsCard.bottom - g_statsCard.top) >= S(205);
    if (rich) {
        int y = g_statsCard.top + S(40);
        COLORREF valColor = g_running ? C_TEXT : RGB(190, 202, 218);
        RECT heroR = {left, y, left + S(226), y + S(46)};
        drawTextIn(dc, b1, heroR, valColor, g_fontHero, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SIZE hs = {};
        HGDIOBJ oldHero = SelectObject(dc, g_fontHero);
        GetTextExtentPoint32W(dc, b1, (int)wcslen(b1), &hs);
        SelectObject(dc, oldHero);
        RECT unitR = {std::min(left + (int)hs.cx + S(8), right - S(42)), y + S(10), right, y + S(38)};
        drawTextIn(dc, L"FPS", unitR, C_MUTED, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        int secTop = g_statsCard.top + S(96);
        int secH = S(42);
        int colW = (right - left) / 3;
        struct Mini { const wchar_t* label; std::wstring value; const wchar_t* unit; };
        Mini mins[3] = {
            {L"平均帧耗时", b2, L"ms"},
            {L"最慢帧", b3, L"ms"},
            {L"渲染帧数", b4, L"帧"}
        };
        for (int i = 0; i < 3; ++i) {
            int colL = left + i * colW + (i == 0 ? 0 : S(10));
            int colR = left + (i + 1) * colW - (i == 2 ? 0 : S(6));
            if (i > 0) {
                int vx = left + i * colW;
                fillHairline(dc, vx, secTop + S(4), vx + std::max(1, S(1)), secTop + secH - S(4), C_CARD_BORDER);
            }
            RECT lr = {colL, secTop, colR, secTop + S(15)};
            RECT vr = {colL, secTop + S(14), colR, secTop + secH};
            drawTextIn(dc, mins[i].label, lr, C_MUTED, g_fontStatLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            drawTextIn(dc, mins[i].unit, lr, C_DIM, g_fontStatLabel, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            drawTextIn(dc, mins[i].value, vr, valColor, g_fontMetric,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        int sparkTop = g_statsCard.top + S(146);
        RECT slR = {left, sparkTop, right, sparkTop + S(17)};
        drawTextIn(dc, L"帧率走势", slR, C_MUTED, g_fontStatLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"近 60 秒", slR, C_DIM, g_fontStatLabel, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        RECT plot = {left, sparkTop + S(18), right, g_statsCard.bottom - S(10)};
        paintFpsSparkline(dc, plot);
        return;
    }

    // Compact card (short window): 2x2 hairline grid, no sparkline.
    int top = g_statsCard.top + S(42);
    int bottom = g_statsCard.bottom - S(10);
    int midX = (left + right) / 2;
    int midY = top + (bottom - top) / 2;
    fillHairline(dc, left, midY, right, midY + std::max(1, S(1)), C_CARD_BORDER);
    fillHairline(dc, midX, top + S(8), midX + std::max(1, S(1)), bottom - S(8), C_CARD_BORDER);
    struct Stat { const wchar_t* label; std::wstring value; const wchar_t* unit; };
    Stat stats[4] = {
        {L"FPS", b1, L"帧/秒"},
        {L"平均帧耗时", b2, L"ms"},
        {L"最慢帧", b3, L"ms"},
        {L"渲染帧数", b4, L"帧"}
    };
    for (int i = 0; i < 4; ++i) {
        bool col = (i % 2) != 0;
        bool row = (i / 2) != 0;
        int cellL = col ? midX + S(13) : left;
        int cellR = col ? right : midX - S(13);
        int cellT = row ? midY + S(6) : top;
        int cellB = row ? bottom : midY - S(6);
        RECT lr = {cellL, cellT, cellR, cellT + S(18)};
        RECT vr = {cellL, cellT + S(15), cellR, cellB};
        drawTextIn(dc, stats[i].label, lr, C_MUTED, g_fontStatLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, stats[i].value, vr, g_running ? C_TEXT : RGB(190, 202, 218),
                   g_fontStatValue, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        drawTextIn(dc, stats[i].unit, lr, C_DIM, g_fontStatLabel, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

static COLORREF logLineColor(const std::wstring& s) {
    if (s.find(L"[error]") != std::wstring::npos || s.find(L"失败") != std::wstring::npos ||
        s.find(L"错误") != std::wstring::npos || s.find(L"丢失") != std::wstring::npos ||
        s.find(L"DEVICE_REMOVED") != std::wstring::npos || s.find(L"DEVICE_RESET") != std::wstring::npos ||
        s.find(L"DEVICE_HUNG") != std::wstring::npos) return C_LOG_ERROR;
    if (s.find(L"[warn]") != std::wstring::npos) return C_LOG_WARN;
    if (s.find(L"[stat]") != std::wstring::npos) return C_LOG_STAT;
    if (s.find(L"[stage]") != std::wstring::npos) return C_LOG_STAGE;
    if (s.find(L"[summary]") != std::wstring::npos || s.find(L"✓") != std::wstring::npos) return C_LOG_OK;
    return C_LOG_NORMAL;
}

static void paintLogCard(HDC dc) {
    fillRound(dc, g_logCard, S(14), C_CARD, C_CARD_BORDER);
    int pad = S(12);
    RECT titleR = {g_logCard.left + pad, g_logCard.top + S(8), g_logCard.left + pad + S(112), g_logCard.top + S(34)};
    drawTextIn(dc, L"运行日志", titleR, C_TEXT, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT metaR = {titleR.right + S(8), g_logCard.top + S(8), g_logCard.right - pad, g_logCard.top + S(34)};
    drawTextIn(dc, L"实时写入 .log · Ctrl+C 复制", metaR, C_MUTED, g_fontSmall,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    int lineY = g_logCard.top + S(39);
    fillHairline(dc, g_logCard.left + pad, lineY, g_logCard.right - pad, lineY + std::max(1, S(1)),
                 C_CARD_BORDER);

    RECT body = g_logBodyRect;
    int viewW = std::max(1, (int)(body.right - body.left));
    int viewH = std::max(1, (int)(body.bottom - body.top));
    int textW = std::max(1, viewW - S(18));
    g_logViewH = viewH;

    struct LogDrawLine { int y; int h; COLORREF color; std::wstring text; };
    std::vector<LogDrawLine> lines;
    int contentH = 0;
    if (!g_allLog.empty()) {
        HGDIOBJ old = SelectObject(dc, g_fontMono);
        size_t start = 0;
        lines.reserve(64);
        while (start < g_allLog.size()) {
            size_t end = g_allLog.find(L'\n', start);
            if (end == std::wstring::npos) end = g_allLog.size();
            std::wstring ln = g_allLog.substr(start, end - start);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            if (!ln.empty()) {
                RECT mr = {0, 0, textW, 0};
                DrawTextW(dc, ln.c_str(), (int)ln.size(), &mr,
                          DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
                int lh = std::max((int)mr.bottom, S(16)) + S(4);
                lines.push_back({contentH, lh, logLineColor(ln), std::move(ln)});
                contentH += lh;
            }
            start = end + 1;
        }
        SelectObject(dc, old);
    }
    g_logContentH = contentH;
    int maxScroll = std::max(0, contentH - viewH);
    if (g_logFollow) g_logScroll = maxScroll;
    if (g_logScroll < 0) g_logScroll = 0;
    if (g_logScroll > maxScroll) g_logScroll = maxScroll;

    int saved = SaveDC(dc);
    IntersectClipRect(dc, body.left, body.top, body.right, body.bottom);
    if (lines.empty()) {
        RECT er = {body.left, body.top, body.right, body.bottom};
        drawTextIn(dc, L"暂无日志", er, C_DIM, g_fontMono, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        HGDIOBJ old = SelectObject(dc, g_fontMono);
        SetBkMode(dc, TRANSPARENT);
        for (const auto& ln : lines) {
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
        fillRound(dc, track, sw / 2, RGB(18, 27, 38), RGB(18, 27, 38));
        int thumbH = std::max(S(26), (int)((long long)viewH * viewH / std::max(1, contentH)));
        int thumbY = body.top + (int)((long long)(viewH - thumbH) * g_logScroll / std::max(1, maxScroll));
        RECT thumb = {sx, thumbY, sx + sw, thumbY + thumbH};
        fillRound(dc, thumb, sw / 2, RGB(62, 80, 104), RGB(62, 80, 104));
    }
}

static void paintMain(HDC target, int w, int h) {
    HDC dc = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
    HGDIOBJ oldBmp = SelectObject(dc, bmp);

    HBRUSH bg = CreateSolidBrush(C_BG);
    RECT full = {0, 0, w, h};
    FillRect(dc, &full, bg);
    DeleteObject(bg);

    int M = S(22);
    // ----- Header -----
    // Adapter pill (measured first so the title never collides with it)
    std::wstring adapter = g_adapterDesc.empty() ? L"GPU 初始化中…" : g_adapterDesc;
    if (!g_initAttempted) adapter = L"GPU 初始化中…";
    else if (!g_d3dOk && g_driverType == L"-") adapter = L"未检测到 GPU";
    SIZE ts = {};
    HGDIOBJ oldF = SelectObject(dc, g_fontSmall);
    GetTextExtentPoint32W(dc, adapter.c_str(), (int)adapter.size(), &ts);
    SelectObject(dc, oldF);
    int pillW = std::min(S(340), std::max(S(150), (int)ts.cx + S(42)));
    RECT pill = {w - M - pillW, S(19), w - M, S(19) + S(34)};

    RECT logo = {M, S(16), M + S(40), S(16) + S(40)};
    fillRound(dc, logo, S(11), C_ACCENT, C_ACCENT);
    {
        int lcx = (logo.left + logo.right) / 2;
        int lcy = (logo.top + logo.bottom) / 2;
        POINT tri[3] = {
            {lcx - S(5), lcy - S(8)},
            {lcx - S(5), lcy + S(8)},
            {lcx + S(8), lcy}
        };
        HBRUSH markBrush = CreateSolidBrush(RGB(255, 255, 255));
        HGDIOBJ oldMarkB = SelectObject(dc, markBrush);
        HGDIOBJ oldMarkP = SelectObject(dc, GetStockObject(NULL_PEN));
        Polygon(dc, tri, 3);
        int nr = S(3);
        for (int k = 0; k < 3; ++k) {
            Ellipse(dc, tri[k].x - nr, tri[k].y - nr, tri[k].x + nr, tri[k].y + nr);
        }
        SelectObject(dc, oldMarkP);
        SelectObject(dc, oldMarkB);
        DeleteObject(markBrush);
        // tiny status-green node echoes the app icon
        HBRUSH nodeB = CreateSolidBrush(C_GREEN);
        HGDIOBJ oldNB = SelectObject(dc, nodeB);
        HGDIOBJ oldNP = SelectObject(dc, GetStockObject(NULL_PEN));
        int nd = S(5);
        int nx = logo.right - S(11), ny = logo.top + S(6);
        Ellipse(dc, nx, ny, nx + nd, ny + nd);
        SelectObject(dc, oldNP);
        SelectObject(dc, oldNB);
        DeleteObject(nodeB);
    }

    int titleRight = std::max(M + S(200), (int)pill.left - S(12));
    RECT titleR = {M + S(54), S(10), titleRight, S(40)};
    drawTextIn(dc, L"A825 GPU 渲染自测", titleR, C_TEXT, g_fontTitle,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT subR = {M + S(55), S(40), titleRight, S(61)};
    drawTextIn(dc, L"Adreno 825 · Windows ARM64 · D3D11 压力自测", subR, C_MUTED, g_fontSubtitle,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    fillRound(dc, pill, S(17), RGB(16, 28, 43), RGB(35, 59, 86));
    HBRUSH dotB = CreateSolidBrush((g_driverType.find(L"WARP") != std::wstring::npos) ? C_AMBER :
                                  (g_d3dOk ? C_GREEN : C_DIM));
    HGDIOBJ oldDot = SelectObject(dc, dotB);
    HGDIOBJ oldDotPen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, pill.left + S(12), pill.top + S(12), pill.left + S(22), pill.top + S(22));
    SelectObject(dc, oldDotPen);
    SelectObject(dc, oldDot);
    DeleteObject(dotB);
    RECT pillText = {pill.left + S(28), pill.top, pill.right - S(10), pill.bottom};
    drawTextIn(dc, adapter, pillText, RGB(190, 214, 240), g_fontSmall,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    fillHairline(dc, M, S(80), w - M, S(80) + std::max(1, S(1)), C_HAIRLINE);

    // ----- Canvas card -----
    fillRound(dc, g_canvasCard, S(14), C_CARD, C_CARD_BORDER);
    RECT capR = {g_canvasCard.left + S(16), g_canvasCard.top + S(8),
                 g_canvasCard.left + S(128), g_canvasCard.top + S(38)};
    drawTextIn(dc, L"实时渲染预览", capR, C_TEXT, g_fontCardTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT infoR = {capR.right + S(8), g_canvasCard.top + S(8),
                  g_canvasCard.right - S(16), g_canvasCard.top + S(38)};
    wchar_t info[128];
    if (g_d3dOk) {
        swprintf_s(info, L"%d 次迭代 · 渲染区 %ux%u · 输出 %ux%u",
                   g_iterations, g_renderW, g_renderH, g_backW, g_backH);
    } else {
        swprintf_s(info, L"等待 D3D11 初始化");
    }
    drawTextIn(dc, info, infoR, C_MUTED, g_fontSmall, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // ----- Right column -----
    paintStatsCard(dc);

    drawButton(dc, g_rectStart, L"开始测试", BTN_START, true);
    drawButton(dc, g_rectStop, L"停止测试", BTN_STOP, false);
    drawButton(dc, g_rectCopy, L"复制日志", BTN_COPY, false, true);
    drawButton(dc, g_rectOpen, L"打开目录", BTN_OPEN, false, true);

    fillRound(dc, g_statusRect, S(10), RGB(15, 22, 31), C_CARD_BORDER);
    {
        HBRUSH db = CreateSolidBrush(statusColor());
        HGDIOBJ od = SelectObject(dc, db);
        HGDIOBJ odp = SelectObject(dc, GetStockObject(NULL_PEN));
        int cy = (g_statusRect.top + g_statusRect.bottom) / 2;
        int cx = g_statusRect.left + S(14);
        Ellipse(dc, cx, cy - S(4), cx + S(8), cy + S(4));
        SelectObject(dc, odp);
        SelectObject(dc, od);
        DeleteObject(db);
        RECT hintR = {g_statusRect.right - S(78), g_statusRect.top, g_statusRect.right - S(12), g_statusRect.bottom};
        drawTextIn(dc, L"空格 启停", hintR, C_DIM, g_fontSmall,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        RECT sr = {g_statusRect.left + S(28), g_statusRect.top, hintR.left - S(6), g_statusRect.bottom};
        drawTextIn(dc, g_statusText, sr, C_TEXT, g_fontSmall,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    paintLogCard(dc);

    // Toast
    if (!g_toastText.empty() && GetTickCount64() < g_toastUntil) {
        HGDIOBJ old = SelectObject(dc, g_fontSmall);
        SIZE ts2 = {};
        GetTextExtentPoint32W(dc, g_toastText.c_str(), (int)g_toastText.size(), &ts2);
        SelectObject(dc, old);
        int tw = ts2.cx + S(28);
        int th = S(32);
        int tx = (w - tw) / 2;
        int ty = h - S(28) - th;
        RECT tr = {tx, ty, tx + tw, ty + th};
        fillRound(dc, tr, S(16), RGB(28, 42, 60), RGB(56, 82, 116));
        drawTextIn(dc, g_toastText, tr, C_TEXT, g_fontSmall, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    BitBlt(target, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

static void paintRenderIdle(HDC dc, const RECT& rc) {
    HBRUSH bg = CreateSolidBrush(RGB(8, 12, 18));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    // Measuring-grid backdrop: this viewport is the benchmark surface itself.
    HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(14, 22, 32));
    HGDIOBJ oldP = SelectObject(dc, gridPen);
    for (int x = rc.left + S(32); x < rc.right; x += S(32)) {
        MoveToEx(dc, x, rc.top, nullptr);
        LineTo(dc, x, rc.bottom);
    }
    for (int y = rc.top + S(32); y < rc.bottom; y += S(32)) {
        MoveToEx(dc, rc.left, y, nullptr);
        LineTo(dc, rc.right, y);
    }
    SelectObject(dc, oldP);
    DeleteObject(gridPen);

    // Instrument-style corner brackets.
    {
        HPEN brPen = CreatePen(PS_SOLID, std::max(1, S(2)), RGB(40, 66, 94));
        HGDIOBJ oldBP = SelectObject(dc, brPen);
        int in = S(16), arm = S(18);
        int l = rc.left + in, t = rc.top + in, r = rc.right - in, b = rc.bottom - in;
        MoveToEx(dc, l, t + arm, nullptr); LineTo(dc, l, t); LineTo(dc, l + arm, t);
        MoveToEx(dc, r - arm, t, nullptr); LineTo(dc, r, t); LineTo(dc, r, t + arm);
        MoveToEx(dc, l, b - arm, nullptr); LineTo(dc, l, b); LineTo(dc, l + arm, b);
        MoveToEx(dc, r - arm, b, nullptr); LineTo(dc, r, b); LineTo(dc, r, b - arm);
        SelectObject(dc, oldBP);
        DeleteObject(brPen);
    }

    bool failed = g_initAttempted && !g_d3dOk;
    int cx = rc.left + w / 2;
    int cy = rc.top + h / 2;
    int ringD = S(72);
    int blockH = ringD + S(16) + S(24) + S(8) + S(18);
    int startY = cy - blockH / 2;
    RECT ring = {cx - ringD / 2, startY, cx + ringD / 2, startY + ringD};
    RECT outer = {ring.left - S(8), ring.top - S(8), ring.right + S(8), ring.bottom + S(8)};
    strokeRound(dc, outer, ringD / 2 + S(8), RGB(23, 42, 62), (float)std::max(1, S(1)));
    if (!failed) {
        fillRound(dc, ring, ringD / 2, RGB(12, 23, 37), RGB(46, 80, 112));
        int tcx = cx + S(2);
        int tcy = startY + ringD / 2;
        POINT tri[3] = {
            {tcx - S(7), tcy - S(10)},
            {tcx - S(7), tcy + S(10)},
            {tcx + S(10), tcy}
        };
        HBRUSH tb = CreateSolidBrush(RGB(238, 246, 255));
        HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
        HGDIOBJ ob = SelectObject(dc, tb);
        Polygon(dc, tri, 3);
        int nr = S(3);
        for (int k = 0; k < 3; ++k) {
            Ellipse(dc, tri[k].x - nr, tri[k].y - nr, tri[k].x + nr, tri[k].y + nr);
        }
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(tb);
    } else {
        fillRound(dc, ring, ringD / 2, RGB(35, 16, 19), RGB(122, 48, 52));
        RECT bar = {cx - S(3), startY + S(17), cx + S(3), startY + S(40)};
        fillRound(dc, bar, S(3), C_RED, C_RED);
        HBRUSH db = CreateSolidBrush(C_RED);
        HGDIOBJ od = SelectObject(dc, db);
        HGDIOBJ odp = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, cx - S(4), startY + S(45), cx + S(4), startY + S(53));
        SelectObject(dc, odp);
        SelectObject(dc, od);
        DeleteObject(db);
    }

    RECT t1 = {rc.left, startY + ringD + S(16), rc.right, startY + ringD + S(40)};
    RECT t2 = {rc.left, startY + ringD + S(48), rc.right, startY + ringD + S(66)};
    if (failed) {
        drawTextIn(dc, L"D3D11 初始化失败", t1, C_RED, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"请查看右侧运行日志中的 [d3d] 错误信息", t2, C_MUTED, g_fontSmall,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        drawTextIn(dc, L"等待开始测试", t1, C_TEXT, g_fontIdleTitle, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawTextIn(dc, L"点击右侧「开始测试」运行 GPU 分形压力自测", t2, C_MUTED, g_fontSmall,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // Viewport footer readout.
    if (h > S(220)) {
        RECT footL = {rc.left + S(18), rc.bottom - S(30), rc.left + S(280), rc.bottom - S(12)};
        wchar_t leftText[96];
        swprintf_s(leftText, L"分形 Shader · %d 次迭代 · %ux%u 上限", g_iterations, kMaxRenderW, kMaxRenderH);
        drawTextIn(dc, leftText, footL, C_DIM, g_fontSmall, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT footR = {rc.right - S(240), rc.bottom - S(30), rc.right - S(18), rc.bottom - S(12)};
        drawTextIn(dc, L"D3D11 · BGRA8 · PRESENT(0,0)", footR, C_DIM, g_fontMono,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

static void layoutControls(int w, int h) {
    int M = S(22);
    int contentTop = S(16) + S(64) + S(12);
    int contentBottom = std::max(contentTop + S(200), h - M);

    int sidebarW = std::min(S(390), std::max(S(300), w / 3));
    if (w - 2 * M - sidebarW - S(16) < S(260)) {
        sidebarW = std::max(S(240), w - 2 * M - S(16) - S(260));
    }
    int sidebarLeft = w - M - sidebarW;
    int canvasRight = sidebarLeft - S(16);

    g_canvasCard = {M, contentTop, canvasRight, contentBottom};
    int pad = S(10);
    g_renderRect = {g_canvasCard.left + pad, g_canvasCard.top + S(44),
                    g_canvasCard.right - pad, g_canvasCard.bottom - pad};
    if (g_render) {
        MoveWindow(g_render, g_renderRect.left, g_renderRect.top,
                   std::max(1, (int)(g_renderRect.right - g_renderRect.left)),
                   std::max(1, (int)(g_renderRect.bottom - g_renderRect.top)), TRUE);
    }

    int y = contentTop;
    int contentH = contentBottom - contentTop;
    int statsH = (contentH < S(560)) ? S(176) : S(224);
    g_statsCard = {sidebarLeft, y, w - M, y + statsH};
    y += statsH + S(10);

    int gap = S(10);
    int half = (sidebarW - gap) / 2;
    int btnH = S(46);
    g_rectStart = {sidebarLeft, y, sidebarLeft + half, y + btnH};
    g_rectStop = {sidebarLeft + half + gap, y, w - M, y + btnH};
    y += btnH + S(9);

    int smallH = S(36);
    g_rectCopy = {sidebarLeft, y, sidebarLeft + half, y + smallH};
    g_rectOpen = {sidebarLeft + half + gap, y, w - M, y + smallH};
    y += smallH + S(9);

    int statusH = S(34);
    g_statusRect = {sidebarLeft, y, w - M, y + statusH};
    y += statusH + S(10);

    g_logCard = {sidebarLeft, y, w - M, contentBottom};
    int lpad = S(12);
    g_logBodyRect = {sidebarLeft + lpad, y + S(45), w - M - lpad, contentBottom - S(10)};
    if (g_logBodyRect.bottom <= g_logBodyRect.top) g_logBodyRect.bottom = g_logBodyRect.top + 1;
}

static void copyLogToClipboard() {
    if (!OpenClipboard(g_main)) {
        showToast(L"无法打开剪贴板");
        return;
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
    showToast(ok ? L"日志已复制到剪贴板" : L"复制日志失败");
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
    InvalidateRect(g_main, nullptr, FALSE);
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
            InvalidateRect(g_main, nullptr, FALSE);
            return;
        }
    }
    g_focusButton = BTN_NONE;
    g_showFocus = false;
    InvalidateRect(g_main, nullptr, FALSE);
}

static void handleKey(WPARAM vk) {
    if (vk == VK_TAB) {
        cycleFocus((GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return;
    }
    if (vk == VK_RETURN) {
        if (g_showFocus && g_focusButton != BTN_NONE && isButtonEnabled(g_focusButton)) {
            activateButton(g_focusButton);
        }
        return;
    }
    if (vk == VK_ESCAPE) {
        if (g_showFocus || g_focusButton != BTN_NONE) {
            g_focusButton = BTN_NONE;
            g_showFocus = false;
            InvalidateRect(g_main, nullptr, FALSE);
        }
        return;
    }
    if (vk == VK_SPACE) {
        if (g_showFocus && g_focusButton != BTN_NONE) {
            if (isButtonEnabled(g_focusButton)) activateButton(g_focusButton);
        } else if (g_running) {
            stopTest();
        } else {
            startTest();
        }
        InvalidateRect(g_main, nullptr, FALSE);
    } else if (vk == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        copyLogToClipboard();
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
                    RECT rc;
                    GetClientRect(g_render, &rc);
                    resizeSwap((UINT)std::max<LONG>(1, rc.right - rc.left),
                               (UINT)std::max<LONG>(1, rc.bottom - rc.top));
                }
                InvalidateRect(hwnd, nullptr, FALSE);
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
            if (w > 0 && h > 0) paintMain(dc, w, h);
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
                InvalidateRect(hwnd, nullptr, FALSE);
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
            if (g_hotButton != BTN_NONE) {
                g_hotButton = BTN_NONE;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            if (g_showFocus || g_focusButton != BTN_NONE) {
                g_focusButton = BTN_NONE;
                g_showFocus = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            int id = hitButton(x, y);
            if (id != BTN_NONE && isButtonEnabled(id)) {
                g_pressedButton = id;
                SetFocus(hwnd);
                SetCapture(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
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
                else InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int maxScroll = std::max(0, g_logContentH - g_logViewH);
            int step = S(44) * delta / WHEEL_DELTA;
            g_logScroll -= step;
            if (g_logScroll < 0) g_logScroll = 0;
            if (g_logScroll > maxScroll) g_logScroll = maxScroll;
            g_logFollow = (g_logScroll >= maxScroll);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                int id = hitButton(pt.x, pt.y);
                if (id != BTN_NONE && isButtonEnabled(id)) {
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
                    g_toastText.clear();
                    KillTimer(hwnd, 1);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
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
                RECT rrc;
                GetClientRect(g_render, &rrc);
                resizeSwap((UINT)std::max<LONG>(1, rrc.right - rrc.left),
                           (UINT)std::max<LONG>(1, rrc.bottom - rrc.top));
            }
            InvalidateRect(hwnd, nullptr, TRUE);
            InvalidateRect(g_render, nullptr, FALSE);
            return 0;
        }
        case WM_DESTROY:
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

    g_main = CreateWindowExW(0, kMainClass, L"A825 GPU 渲染自测 v1.6",
                             WS_OVERLAPPEDWINDOW | WS_VISIBLE,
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

    g_render = CreateWindowExW(0, kRenderClass, L"", WS_CHILD | WS_VISIBLE,
                               0, 0, 10, 10, g_main, nullptr, g_inst, nullptr);

    if (g_logFile == INVALID_HANDLE_VALUE) openLogFile();

    logLine(L"A825 GPU 渲染自测 v1.6 (Windows ARM64 / D3D11)");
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

    RECT rc;
    GetClientRect(g_main, &rc);
    layoutControls(rc.right - rc.left, rc.bottom - rc.top);
    ShowWindow(g_main, nCmdShow);
    UpdateWindow(g_main);

    if (initD3D(g_render)) {
        logLine(L"[d3d] 初始化完成 ✓ 可点击「开始测试」");
        updateHeader(L"就绪 · 点击「开始测试」");
    } else {
        logLine(L"[d3d] 初始化失败 ✗ 无法运行 GPU 自测（见上方错误）");
        updateHeader(L"初始化失败 · 查看运行日志");
    }
    InvalidateRect(g_main, nullptr, FALSE);
    InvalidateRect(g_render, nullptr, FALSE);

    bool loop = true;
    while (loop) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { loop = false; break; }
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
    if (g_fontHero) DeleteObject(g_fontHero);
    if (g_fontMetric) DeleteObject(g_fontMetric);
    if (g_gdiplusToken) { Gdiplus::GdiplusShutdown(g_gdiplusToken); g_gdiplusToken = 0; }
    return 0;
}
