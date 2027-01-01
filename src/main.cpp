#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "shaders_vs.h"
#include "shaders_ps.h"

#ifndef PROCESSOR_ARCHITECTURE_ARM64
#define PROCESSOR_ARCHITECTURE_ARM64 12
#endif

static const wchar_t* kMainClass = L"A825GpuSelfTestMain";
static const wchar_t* kRenderClass = L"A825RenderChild";

enum ControlId : int {
    IDC_RENDER = 100,
    IDC_HEADER = 101,
    IDC_LOG = 102,
    IDC_START = 103,
    IDC_STOP = 104,
    IDC_COPY = 105,
    IDC_OPEN = 106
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
static HWND g_header = nullptr;
static HWND g_log = nullptr;
static HWND g_btnStart = nullptr;
static HWND g_btnStop = nullptr;
static HWND g_btnCopy = nullptr;
static HWND g_btnOpen = nullptr;

static HFONT g_fontUi = nullptr;
static HFONT g_fontMono = nullptr;
static HBRUSH g_brushPanel = nullptr;
static HBRUSH g_brushEdit = nullptr;

static ID3D11Device* g_device = nullptr;
static ID3D11DeviceContext* g_context = nullptr;
static IDXGISwapChain* g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static ID3D11VertexShader* g_vs = nullptr;
static ID3D11PixelShader* g_ps = nullptr;
static ID3D11Buffer* g_cb = nullptr;

static bool g_d3dOk = false;
static bool g_running = false;
static UINT g_renderW = 0;
static UINT g_renderH = 0;
static UINT g_layoutRenderW = 0;
static UINT g_layoutRenderH = 0;
static int g_iterations = 32;
static D3D_FEATURE_LEVEL g_featureLevel = (D3D_FEATURE_LEVEL)0;
static std::wstring g_adapterDesc = L"(未初始化)";
static std::wstring g_driverType = L"-";
static std::wstring g_logDir;
static std::wstring g_logPath;
static HANDLE g_logFile = INVALID_HANDLE_VALUE;
static std::wstring g_allLog;

static LARGE_INTEGER g_qpf = {};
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

static double nowSec() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)(c.QuadPart - g_qpf.QuadPart) / (double)g_qpf.QuadPart;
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

static std::wstring shortTime() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[32];
    swprintf_s(buf, L"%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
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

static void appendEditText(const std::wstring& text) {
    if (!g_log) return;
    int len = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, len, len);
    std::wstring withCrlf = text;
    withCrlf += L"\r\n";
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)withCrlf.c_str());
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
        writeUtf8(g_logFile, line + L"\r\n");
        FlushFileBuffers(g_logFile);
    }
    appendEditText(line);
}

static void logf(const wchar_t* fmt, ...) {
    wchar_t buf[1200];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    logLine(buf);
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
    if (!g_header) return;
    std::wstring text = L"Adapter: " + g_adapterDesc + L"  [" + g_driverType + L"]\n" + state;
    SetWindowTextW(g_header, text.c_str());
}

static void cleanupD3D() {
    g_d3dOk = false;
    if (g_context) g_context->ClearState();
    if (g_cb) { g_cb->Release(); g_cb = nullptr; }
    if (g_ps) { g_ps->Release(); g_ps = nullptr; }
    if (g_vs) { g_vs->Release(); g_vs = nullptr; }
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

static bool initD3D(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    UINT w = (UINT)std::max<LONG>(1, rc.right - rc.left);
    UINT h = (UINT)std::max<LONG>(1, rc.bottom - rc.top);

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

    // Adapter info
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
    logf(L"[d3d] DriverType=%s FeatureLevel=%s (0x%X) SwapChain=%ux%u fmt=BGRA8 discard",
         g_driverType.c_str(), featureLevelName(g_featureLevel), (unsigned)g_featureLevel, w, h);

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

    logf(L"[d3d] Shader 字节码: VS=%zu bytes PS=%zu bytes, 迭代=%d",
         sizeof(g_VSShader), sizeof(g_PSShader), g_iterations);
    g_d3dOk = true;
    updateHeader(L"状态: 就绪");
    return true;
}

static void resizeSwap(UINT w, UINT h) {
    if (!g_d3dOk || !g_swap || !g_context || w == 0 || h == 0) return;
    if (w == g_renderW && h == g_renderH && g_rtv != nullptr) return;
    g_context->OMSetRenderTargets(0, nullptr, nullptr);
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_context->Flush();
    HRESULT hr = g_swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) {
        logf(L"[d3d] ResizeBuffers(%ux%u) 失败: %s", w, h, formatHr(hr).c_str());
        return;
    }
    g_renderW = w;
    g_renderH = h;
    hr = createRenderTarget();
    if (FAILED(hr)) {
        logf(L"[d3d] resize 后创建 RTV 失败: %s", formatHr(hr).c_str());
        return;
    }
    g_havePrev = false; // 避免把 resize 间隔计入帧耗时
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
}

static void startTest() {
    if (g_running) return;
    if (!g_d3dOk) {
        logLine(L"[app] D3D11 未初始化成功，无法开始测试（详见上方错误）");
        return;
    }
    resetStats();
    g_running = true;
    EnableWindow(g_btnStart, FALSE);
    EnableWindow(g_btnStop, TRUE);
    logLine(L"=== 开始 GPU 渲染自测 ===");
    logf(L"[config] 迭代=%d 分辨率=%ux%u 同步=Present(1,0) 渲染目标=BGRA8",
         g_iterations, g_renderW, g_renderH);
    updateHeader(L"状态: 运行中 (等待首帧…)");
}

static void stopTest() {
    if (!g_running) return;
    g_running = false;
    double dur = nowSec() - g_testStart;
    if (g_totalFrames > 0 && dur > 0) {
        double avg = g_totalSumMs / (double)g_totalFrames;
        double fps = (double)g_totalFrames / dur;
        logf(L"[summary] 帧数=%llu 时长=%.2fs 平均FPS=%.2f 平均帧耗时=%.2f ms 最小=%.2f ms 最大=%.2f ms",
             (unsigned long long)g_totalFrames, dur, fps, avg, g_totalMinMs, g_totalMaxMs);
    } else {
        logLine(L"[summary] 未记录到有效帧");
    }
    EnableWindow(g_btnStart, TRUE);
    EnableWindow(g_btnStop, FALSE);
    updateHeader(L"状态: 已停止");
}

static void handleDeviceLost(HRESULT hr) {
    logf(L"[error] Present 失败: %s", formatHr(hr).c_str());
    if (g_device) {
        HRESULT reason = g_device->GetDeviceRemovedReason();
        logf(L"[error] GetDeviceRemovedReason=%s", formatHr(reason).c_str());
    }
    stopTest();
    g_d3dOk = false;
    EnableWindow(g_btnStart, FALSE);
    updateHeader(L"状态: 设备错误/丢失，可重启应用重试（详见日志）");
}

static void renderFrame() {
    if (!g_d3dOk || !g_running || !g_device || !g_context || !g_swap || !g_rtv) return;
    if (g_renderW == 0 || g_renderH == 0) return;

    double now = nowSec();
    if (g_frames == 0) {
        g_testStart = now;
        g_windowStart = now;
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

    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    vp.Width = (float)g_renderW;
    vp.Height = (float)g_renderH;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    g_context->RSSetViewports(1, &vp);
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);

    const float clearColor[4] = {0.04f, 0.05f, 0.08f, 1.0f};
    g_context->ClearRenderTargetView(g_rtv, clearColor);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_context->VSSetShader(g_vs, nullptr, 0);
    g_context->PSSetShader(g_ps, nullptr, 0);
    g_context->PSSetConstantBuffers(0, 1, &g_cb);
    g_context->Draw(3, 0);

    HRESULT hr = g_swap->Present(1, 0);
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
    if (g_windowFrames > 0 && (after - g_windowStart) >= 1.0) {
        double winSec = after - g_windowStart;
        double fps = (double)g_windowFrames / winSec;
        double avg = g_windowSumMs / (double)g_windowFrames;
        logf(L"[stat] t=%.1fs fps=%.1f avg=%.2fms min=%.2fms max=%.2fms frames=%llu iter=%d res=%ux%u",
             after - g_testStart, fps, avg, g_windowMinMs, g_windowMaxMs,
             (unsigned long long)g_windowFrames, g_iterations, g_renderW, g_renderH);
        wchar_t buf[256];
        swprintf_s(buf, L"状态: 运行中 | FPS %.1f | avg %.2f ms | max %.2f ms | 帧数 %llu",
                   fps, avg, g_windowMaxMs, (unsigned long long)g_frames);
        updateHeader(buf);
        g_windowStart = after;
        g_windowFrames = 0;
        g_windowSumMs = 0;
        g_windowMinMs = 1e9;
        g_windowMaxMs = 0;
    }
}

static void layoutControls(int w, int h) {
    if (!g_render) return;
    int panelW = 360;
    if (w < 700) panelW = std::max(240, w / 3);
    int renderW = std::max(1, w - panelW);
    MoveWindow(g_render, 0, 0, renderW, h, TRUE);
    g_layoutRenderW = (UINT)renderW;
    g_layoutRenderH = (UINT)std::max(1, h);

    int x = renderW + 12;
    int pw = std::max(120, w - x - 12);
    int y = 10;
    MoveWindow(g_header, x, y, pw, 56, TRUE);
    y += 64;
    int bottomArea = 92;
    int logH = std::max(80, h - y - bottomArea);
    MoveWindow(g_log, x, y, pw, logH, TRUE);
    int row1 = h - 84;
    int row2 = h - 44;
    int half = (pw - 8) / 2;
    MoveWindow(g_btnStart, x, row1, half, 34, TRUE);
    MoveWindow(g_btnStop, x + half + 8, row1, half, 34, TRUE);
    MoveWindow(g_btnCopy, x, row2, half, 34, TRUE);
    MoveWindow(g_btnOpen, x + half + 8, row2, half, 34, TRUE);
}

static void createControls(HWND hwnd) {
    g_render = CreateWindowExW(0, kRenderClass, L"", WS_CHILD | WS_VISIBLE,
                               0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_RENDER, g_inst, nullptr);
    g_header = CreateWindowExW(0, L"STATIC", L"初始化中…",
                               WS_CHILD | WS_VISIBLE | SS_LEFT,
                               0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_HEADER, g_inst, nullptr);
    g_log = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                            0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_LOG, g_inst, nullptr);
    g_btnStart = CreateWindowExW(0, L"BUTTON", L"开始测试",
                                 WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_START, g_inst, nullptr);
    g_btnStop = CreateWindowExW(0, L"BUTTON", L"停止测试",
                                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_STOP, g_inst, nullptr);
    g_btnCopy = CreateWindowExW(0, L"BUTTON", L"复制日志",
                                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_COPY, g_inst, nullptr);
    g_btnOpen = CreateWindowExW(0, L"BUTTON", L"打开日志文件夹",
                                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_OPEN, g_inst, nullptr);

    if (g_header) SendMessageW(g_header, WM_SETFONT, (WPARAM)g_fontUi, TRUE);
    if (g_log) {
        SendMessageW(g_log, WM_SETFONT, (WPARAM)g_fontMono, TRUE);
        SendMessageW(g_log, EM_SETLIMITTEXT, 0, 0);
    }
    if (g_btnStart) SendMessageW(g_btnStart, WM_SETFONT, (WPARAM)g_fontUi, TRUE);
    if (g_btnStop) SendMessageW(g_btnStop, WM_SETFONT, (WPARAM)g_fontUi, TRUE);
    if (g_btnCopy) SendMessageW(g_btnCopy, WM_SETFONT, (WPARAM)g_fontUi, TRUE);
    if (g_btnOpen) SendMessageW(g_btnOpen, WM_SETFONT, (WPARAM)g_fontUi, TRUE);
    EnableWindow(g_btnStop, FALSE);
}

static void copyLogToClipboard() {
    if (!OpenClipboard(g_main)) return;
    EmptyClipboard();
    size_t bytes = (g_allLog.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* p = GlobalLock(hMem);
        if (p) {
            memcpy(p, g_allLog.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

static LRESULT CALLBACK mainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_main = hwnd;
            createControls(hwnd);
            return 0;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                int w = LOWORD(lParam);
                int h = HIWORD(lParam);
                layoutControls(w, h);
                if (g_d3dOk) resizeSwap(g_layoutRenderW, g_layoutRenderH);
            }
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = 900;
            mmi->ptMinTrackSize.y = 560;
            return 0;
        }
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_START: startTest(); return 0;
                case IDC_STOP: stopTest(); return 0;
                case IDC_COPY: copyLogToClipboard(); return 0;
                case IDC_OPEN:
                    if (!g_logDir.empty()) {
                        ShellExecuteW(hwnd, L"open", g_logDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    }
                    return 0;
            }
            break;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND ctl = (HWND)lParam;
            if (ctl == g_header) {
                SetTextColor(hdc, RGB(230, 234, 242));
                SetBkColor(hdc, RGB(22, 27, 36));
                SetBkMode(hdc, TRANSPARENT);
                return (LRESULT)g_brushPanel;
            }
            break;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(225, 232, 244));
            SetBkColor(hdc, RGB(13, 17, 23));
            return (LRESULT)g_brushEdit;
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
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    SetProcessDPIAware();
    QueryPerformanceFrequency(&g_qpf);
    QueryPerformanceCounter(&g_qpf);
    g_inst = hInstance;
    g_brushPanel = CreateSolidBrush(RGB(22, 27, 36));
    g_brushEdit = CreateSolidBrush(RGB(13, 17, 23));
    g_fontUi = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    g_fontMono = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (!g_fontUi) g_fontUi = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (!g_fontMono) g_fontMono = (HFONT)GetStockObject(ANSI_FIXED_FONT);

    WNDCLASSW wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = mainWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g_brushPanel;
    wc.lpszClassName = kMainClass;
    if (!RegisterClassW(&wc)) return 1;

    WNDCLASSW rwc = {};
    rwc.style = CS_HREDRAW | CS_VREDRAW;
    rwc.lpfnWndProc = renderWndProc;
    rwc.hInstance = hInstance;
    rwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    rwc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    rwc.lpszClassName = kRenderClass;
    if (!RegisterClassW(&rwc)) return 1;

    g_main = CreateWindowExW(0, kMainClass, L"A825 GPU 渲染自测 · Windows ARM64",
                             WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1200, 760,
                             nullptr, nullptr, hInstance, nullptr);
    if (!g_main) return 1;

    if (g_logFile == INVALID_HANDLE_VALUE) openLogFile();

    logLine(L"A825 GPU 渲染自测 v1.0 (Windows ARM64 / D3D11)");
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
    } else {
        logLine(L"[d3d] 初始化失败 ✗ 无法运行 GPU 自测（见上方错误）");
        EnableWindow(g_btnStart, FALSE);
    }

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
    if (g_fontUi) DeleteObject(g_fontUi);
    if (g_fontMono) DeleteObject(g_fontMono);
    if (g_brushPanel) DeleteObject(g_brushPanel);
    if (g_brushEdit) DeleteObject(g_brushEdit);
    return 0;
}
