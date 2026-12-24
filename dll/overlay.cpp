// DirectX 11 overlay: hooks IDXGISwapChain::Present / Present1 via the swap
// chain vtable and draws the ImGui menu. It does not touch game memory, game
// input or anti-cheat. Rendering only runs while the menu is open.
#include "overlay.h"
#include "menu.h"

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

// Provided by imgui_impl_win32.cpp; the backend header leaves it commented out
// on purpose (see backend docs).
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

using PresentFn = HRESULT(WINAPI*)(IDXGISwapChain*, UINT, UINT);
using Present1Fn = HRESULT(WINAPI*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
using ResizeBuffersFn = HRESULT(WINAPI*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

PresentFn g_present = nullptr;
Present1Fn g_present1 = nullptr;
ResizeBuffersFn g_resizeBuffers = nullptr;

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
WNDPROC g_originalWndProc = nullptr;
HWND g_gameHwnd = nullptr;
bool g_imguiReady = false;

// Small log file in %TEMP% so injection problems can be checked.
// Does not write next to the game.
constexpr ULONGLONG kNotifyDurationMs = 8000;
ULONGLONG g_overlayReadyAt = 0;
bool g_presentLogged = false;

void LogLine(const char* fmt, ...) {
    char message[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[640];
    int len = snprintf(line, sizeof(line), "[%02d:%02d:%02d] %s\r\n",
        st.wHour, st.wMinute, st.wSecond, message);
    if (len <= 0) return;

    wchar_t temp[MAX_PATH]{};
    DWORD n = GetTempPathW(MAX_PATH, temp);
    if (n == 0) return;
    std::wstring path(temp, n);
    path += L"modsnigas_log.txt";

    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
    CloseHandle(file);
}

void ReleaseRenderTarget() {
    if (g_rtv) {
        if (g_context) g_context->OMSetRenderTargets(0, nullptr, nullptr);
        g_rtv->Release();
        g_rtv = nullptr;
    }
}

LRESULT CALLBACK HookedWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    // INSERT toggles the menu.
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
        if (wParam == VK_INSERT) {
            Menu_Toggle();
            return 1;
        }
    }
    if (msg == WM_KEYUP || msg == WM_SYSKEYUP) {
        if (wParam == VK_INSERT) return 1;
    }
    if (g_imguiReady && Menu_IsOpen()) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return 1;
    }
    return CallWindowProcW(g_originalWndProc, hwnd, msg, wParam, lParam);
}

bool InitOverlay(IDXGISwapChain* swapChain) {
    ID3D11Device* device = nullptr;
    if (FAILED(swapChain->GetDevice(IID_PPV_ARGS(&device))) || !device) return false;

    ID3D11DeviceContext* context = nullptr;
    device->GetImmediateContext(&context);
    if (!context) {
        device->Release();
        return false;
    }

    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swapChain->GetDesc(&desc)) || !desc.OutputWindow) {
        context->Release();
        device->Release();
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // do not write imgui.ini next to the game
    io.LogFilename = nullptr;
    io.MouseDrawCursor = true; // software cursor; the game captures the hardware cursor

    if (!ImGui_ImplWin32_Init(desc.OutputWindow)) {
        ImGui::DestroyContext();
        context->Release();
        device->Release();
        return false;
    }
    if (!ImGui_ImplDX11_Init(device, context)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        context->Release();
        device->Release();
        return false;
    }

    g_gameHwnd = desc.OutputWindow;
    g_device = device;   // keeps the reference returned by GetDevice()
    g_context = context; // keeps the reference returned by GetImmediateContext()

    g_originalWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(g_gameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HookedWndProc)));
    if (!g_originalWndProc) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_gameHwnd = nullptr;
        g_device = nullptr;
        g_context = nullptr;
        context->Release();
        device->Release();
        return false;
    }

    g_imguiReady = true;
    g_overlayReadyAt = GetTickCount64();
    LogLine("overlay ready, hwnd=%p", g_gameHwnd);
    return true;
}

bool NotifyActive() {
    if (!g_imguiReady || g_overlayReadyAt == 0) return false;
    return (GetTickCount64() - g_overlayReadyAt) < kNotifyDurationMs;
}

// Bottom-right "here we are" message, shown once after the DLL loads.
void DrawNotify() {
    const ULONGLONG elapsed = GetTickCount64() - g_overlayReadyAt;
    const ULONGLONG fadeMs = 900;
    float alpha = 1.0f;
    if (elapsed + fadeMs > kNotifyDurationMs) {
        alpha = static_cast<float>(kNotifyDurationMs - elapsed) / static_cast<float>(fadeMs);
    }
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(vp->WorkPos.x + vp->WorkSize.x - 28.0f, vp->WorkPos.y + vp->WorkSize.y - 28.0f),
        ImGuiCond_Always, ImVec2(1.0f, 1.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f, 13.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.063f, 0.078f, 0.88f * alpha));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.21f, 0.82f, 0.50f, alpha));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.21f, 0.82f, 0.50f, alpha));

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoMove;
    ImGui::Begin("##modsnigas_notify", nullptr, flags);
    ImGui::SetWindowFontScale(1.8f);
    ImGui::TextUnformatted("here we are");
    ImGui::End();

    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(3);
}

void RenderMenu(IDXGISwapChain* swapChain) {
    if (!g_imguiReady) {
        if (!InitOverlay(swapChain)) return;
    }

    if (!g_rtv) {
        ID3D11Texture2D* backBuffer = nullptr;
        if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) && backBuffer) {
            g_device->CreateRenderTargetView(backBuffer, nullptr, &g_rtv);
            backBuffer->Release();
        }
        if (!g_rtv) return;
    }

    // Nothing to draw: no ImGui work at all, only the pass-through Present call.
    const bool menuOpen = Menu_IsOpen();
    const bool notify = NotifyActive();
    const bool visuals = Menu_HasOverlayVisuals();
    if (!menuOpen && !notify && !visuals) return;

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    if (visuals) Menu_RenderOverlay();
    if (menuOpen) Menu_Render();
    if (notify) DrawNotify();
    ImGui::Render();

    ID3D11RenderTargetView* oldRtv = nullptr;
    ID3D11DepthStencilView* oldDsv = nullptr;
    g_context->OMGetRenderTargets(1, &oldRtv, &oldDsv);
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if (oldRtv) {
        g_context->OMSetRenderTargets(1, &oldRtv, oldDsv);
        oldRtv->Release();
    } else {
        g_context->OMSetRenderTargets(0, nullptr, nullptr);
    }
    if (oldDsv) oldDsv->Release();
}

HRESULT WINAPI HookedPresent(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags) {
    if (!g_presentLogged) {
        g_presentLogged = true;
        LogLine("first Present after injection");
    }
    RenderMenu(swapChain);
    return g_present(swapChain, syncInterval, flags);
}

HRESULT WINAPI HookedPresent1(IDXGISwapChain1* swapChain, UINT syncInterval, UINT presentFlags,
    const DXGI_PRESENT_PARAMETERS* params) {
    RenderMenu(swapChain);
    return g_present1(swapChain, syncInterval, presentFlags, params);
}

HRESULT WINAPI HookedResizeBuffers(IDXGISwapChain* swapChain, UINT bufferCount, UINT width,
    UINT height, DXGI_FORMAT format, UINT flags) {
    ReleaseRenderTarget();
    if (g_imguiReady) ImGui_ImplDX11_InvalidateDeviceObjects();
    HRESULT hr = g_resizeBuffers(swapChain, bufferCount, width, height, format, flags);
    if (g_imguiReady) ImGui_ImplDX11_CreateDeviceObjects();
    return hr;
}

bool PatchSlot(void** vtable, int index, void* replacement, void** originalOut) {
    DWORD oldProtect = 0;
    if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    if (originalOut) *originalOut = vtable[index];
    vtable[index] = replacement;
    DWORD ignored = 0;
    VirtualProtect(&vtable[index], sizeof(void*), oldProtect, &ignored);
    return true;
}

} // namespace

void Overlay_Start() {
    LogLine("Overlay_Start (pid %lu)", static_cast<unsigned long>(GetCurrentProcessId()));
    Sleep(200);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ModsnigasDummySwapChain";
    RegisterClassExW(&wc);

    HWND dummyHwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
        0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);

    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 1;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = dummyHwnd;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    IDXGISwapChain* dummy = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION, &desc, &dummy, &device, nullptr, &context);
    if (FAILED(hr) || !dummy) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            nullptr, 0, D3D11_SDK_VERSION, &desc, &dummy, &device, nullptr, &context);
    }

    if (SUCCEEDED(hr) && dummy) {
        void** vtable = *reinterpret_cast<void***>(dummy);

        // Present1 (slot 18) exists only on IDXGISwapChain1. Hook it too.
        bool present1Patched = false;
        IDXGISwapChain1* dummy1 = nullptr;
        if (SUCCEEDED(dummy->QueryInterface(IID_PPV_ARGS(&dummy1))) && dummy1) {
            void** vtable1 = *reinterpret_cast<void***>(dummy1);
            if (vtable1 == vtable) {
                present1Patched = PatchSlot(vtable, 18, reinterpret_cast<void*>(&HookedPresent1),
                    reinterpret_cast<void**>(&g_present1));
            }
            dummy1->Release();
        }

        bool presentPatched = PatchSlot(vtable, 8, reinterpret_cast<void*>(&HookedPresent),
            reinterpret_cast<void**>(&g_present));
        bool resizePatched = PatchSlot(vtable, 13, reinterpret_cast<void*>(&HookedResizeBuffers),
            reinterpret_cast<void**>(&g_resizeBuffers));
        LogLine("hooks: present=%d present1=%d resize=%d", presentPatched ? 1 : 0,
            present1Patched ? 1 : 0, resizePatched ? 1 : 0);
    } else {
        LogLine("dummy swapchain failed hr=0x%08lX", static_cast<unsigned long>(hr));
    }

    if (context) context->Release();
    if (device) device->Release();
    if (dummy) dummy->Release();
    if (dummyHwnd) DestroyWindow(dummyHwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}
