// modsnigas injector (UI prototype)
// Finds the running FiveM game process (FiveM_bXXXX_GTAProcess.exe, fallback
// FiveM.exe), injects modsnigas.dll with LoadLibraryW + CreateRemoteThread and
// shows a large "Injected" notification on success.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <string>

namespace {

constexpr int kClientW = 480;
constexpr int kClientH = 320;
constexpr wchar_t kClassName[] = L"ModsnigasInjectorWindow";
constexpr wchar_t kWindowTitle[] = L"modsnigas injector";

// Palette
constexpr COLORREF kColBg = RGB(15, 17, 21);
constexpr COLORREF kColCard = RGB(23, 26, 33);
constexpr COLORREF kColBorder = RGB(36, 40, 50);
constexpr COLORREF kColText = RGB(240, 242, 248);
constexpr COLORREF kColDim = RGB(140, 146, 162);
constexpr COLORREF kColFaint = RGB(96, 102, 118);
constexpr COLORREF kColAccent = RGB(124, 92, 255);
constexpr COLORREF kColAccentHover = RGB(144, 117, 255);
constexpr COLORREF kColAccentDim = RGB(66, 56, 120);
constexpr COLORREF kColGreen = RGB(53, 208, 127);
constexpr COLORREF kColRed = RGB(240, 98, 98);

struct AppState {
    HFONT fontTitle = nullptr;
    HFONT fontBody = nullptr;
    HFONT fontSmall = nullptr;
    HFONT fontButton = nullptr;
    HFONT fontNotify = nullptr;

    DWORD pid = 0;
    bool processFound = false;
    bool injected = false;
    bool busy = false;
    bool hoverButton = false;
    std::wstring errorText;
    std::wstring processName;
    RECT injectRect = { 20, 184, 460, 236 };
};

AppState g_app;

HFONT MakeFont(int px, int weight) {
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

void CreateResources() {
    g_app.fontTitle = MakeFont(30, FW_SEMIBOLD);
    g_app.fontBody = MakeFont(15, FW_MEDIUM);
    g_app.fontSmall = MakeFont(13, FW_NORMAL);
    g_app.fontButton = MakeFont(18, FW_SEMIBOLD);
    g_app.fontNotify = MakeFont(36, FW_BOLD);
}

void DestroyResources() {
    if (g_app.fontTitle) DeleteObject(g_app.fontTitle);
    if (g_app.fontBody) DeleteObject(g_app.fontBody);
    if (g_app.fontSmall) DeleteObject(g_app.fontSmall);
    if (g_app.fontButton) DeleteObject(g_app.fontButton);
    if (g_app.fontNotify) DeleteObject(g_app.fontNotify);
    g_app.fontTitle = g_app.fontBody = g_app.fontSmall = g_app.fontButton = g_app.fontNotify = nullptr;
}

std::wstring FormatWinError(DWORD code) {
    wchar_t* buffer = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    std::wstring text;
    if (len && buffer) {
        text.assign(buffer, len);
        while (!text.empty() && (text.back() == L'\r' || text.back() == L'\n' || text.back() == L' ')) {
            text.pop_back();
        }
    } else {
        text = L"error " + std::to_wstring(code);
    }
    if (buffer) LocalFree(buffer);
    return text;
}

bool ContainsNoCase(const wchar_t* text, const wchar_t* part) {
    const size_t len = wcslen(part);
    if (len == 0) return true;
    for (const wchar_t* p = text; *p; ++p) {
        if (_wcsnicmp(p, part, len) == 0) return true;
    }
    return false;
}

// FiveM runs the game in a build-specific process, for example
// FiveM_b3095_GTAProcess.exe or FiveM_b3889_GTAProcess.exe. The plain
// FiveM.exe is only the launcher and does not draw the game.
bool IsFiveMGameProcess(const wchar_t* exeName) {
    return _wcsnicmp(exeName, L"FiveM", 5) == 0 && ContainsNoCase(exeName, L"GTAProcess");
}

DWORD FindGameProcess(std::wstring& nameOut) {
    DWORD gamePid = 0;
    std::wstring gameName;
    DWORD fallbackPid = 0;

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        nameOut.clear();
        return 0;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (IsFiveMGameProcess(entry.szExeFile)) {
                gamePid = entry.th32ProcessID;
                gameName = entry.szExeFile;
                break;
            }
            if (fallbackPid == 0 && _wcsicmp(entry.szExeFile, L"FiveM.exe") == 0) {
                fallbackPid = entry.th32ProcessID;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    if (gamePid == 0 && fallbackPid != 0) {
        gamePid = fallbackPid;
        gameName = L"FiveM.exe";
    }
    nameOut = gameName;
    return gamePid;
}

void RefreshProcess() {
    std::wstring name;
    DWORD pid = FindGameProcess(name);
    if (pid != g_app.pid) {
        g_app.pid = pid;
        g_app.injected = false;
    }
    g_app.processFound = (pid != 0);
    g_app.processName = name;
}

std::wstring DllPath() {
    wchar_t buffer[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::wstring path(buffer, len);
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        path.clear();
    } else {
        path.resize(slash + 1);
    }
    path += L"modsnigas.dll";
    return path;
}

bool InjectDll(DWORD pid, const std::wstring& dllPath, std::wstring& error) {
    if (GetFileAttributesW(dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        error = L"modsnigas.dll was not found next to the injector.";
        return false;
    }

    HANDLE process = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
            PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid);
    if (!process) {
        error = L"Cannot open the FiveM game process: " + FormatWinError(GetLastError());
        return false;
    }

    bool ok = false;
    void* remote = nullptr;
    HANDLE thread = nullptr;
    const SIZE_T bytes = (dllPath.size() + 1) * sizeof(wchar_t);

    do {
        remote = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote) {
            error = L"Injection failed: " + FormatWinError(GetLastError());
            break;
        }
        if (!WriteProcessMemory(process, remote, dllPath.c_str(), bytes, nullptr)) {
            error = L"Injection failed: " + FormatWinError(GetLastError());
            break;
        }

        HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
        LPTHREAD_START_ROUTINE loadLibrary = kernel32
            ? reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(kernel32, "LoadLibraryW"))
            : nullptr;
        if (!loadLibrary) {
            error = L"Injection failed: LoadLibraryW not found.";
            break;
        }

        thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remote, 0, nullptr);
        if (!thread) {
            error = L"Injection failed: " + FormatWinError(GetLastError());
            break;
        }

        DWORD wait = WaitForSingleObject(thread, 10000);
        if (wait == WAIT_TIMEOUT) {
            error = L"Injection failed: timed out.";
            break;
        }

        DWORD moduleBase = 0;
        if (!GetExitCodeThread(thread, &moduleBase)) {
            error = L"Injection failed: " + FormatWinError(GetLastError());
            break;
        }
        if (moduleBase == 0) {
            error = L"Injection failed: the FiveM game process did not load modsnigas.dll.";
            break;
        }
        ok = true;
    } while (false);

    if (thread) CloseHandle(thread);
    if (remote) VirtualFreeEx(process, remote, 0, MEM_RELEASE);
    CloseHandle(process);
    return ok;
}

// ---------------------------------------------------------------------------
// GDI helpers
// ---------------------------------------------------------------------------
void FillRoundRect(HDC dc, int left, int top, int right, int bottom, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HRGN region = CreateRoundRectRgn(left, top, right, bottom, radius, radius);
    FillRgn(dc, region, brush);
    DeleteObject(region);
    DeleteObject(brush);
}

void StrokeRoundRect(HDC dc, int left, int top, int right, int bottom, int radius, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, left, top, right, bottom, radius, radius);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void DrawTextIn(HDC dc, HFONT font, COLORREF color, RECT rect, const wchar_t* text, UINT flags) {
    SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text, -1, &rect, flags);
}

void Paint(HWND hwnd, HDC target) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int w = rc.right;
    const int h = rc.bottom;

    HDC dc = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, w, h);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);

    HBRUSH background = CreateSolidBrush(kColBg);
    FillRect(dc, &rc, background);
    DeleteObject(background);

    // Header
    FillRoundRect(dc, 20, 23, 25, 53, 5, kColAccent);
    DrawTextIn(dc, g_app.fontTitle, kColText, RECT{ 35, 14, 320, 58 }, L"modsnigas",
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextIn(dc, g_app.fontSmall, kColDim, RECT{ 36, 56, 300, 76 }, L"FiveM Injector",
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextIn(dc, g_app.fontSmall, kColFaint, RECT{ 300, 56, 460, 76 }, L"FiveM b3095+",
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // Status card
    FillRoundRect(dc, 20, 90, 460, 168, 10, kColCard);
    StrokeRoundRect(dc, 20, 90, 460, 168, 10, kColBorder);

    const wchar_t* processLabel = g_app.processFound && !g_app.processName.empty()
        ? g_app.processName.c_str() : L"FiveM game process";
    DrawTextIn(dc, g_app.fontSmall, kColDim, RECT{ 36, 102, 290, 122 }, processLabel,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    DrawTextIn(dc, g_app.fontSmall, kColDim, RECT{ 36, 134, 220, 154 }, L"Status",
        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (g_app.processFound) {
        wchar_t line[64]{};
        wsprintfW(line, L"running \u00B7 PID %lu", static_cast<unsigned long>(g_app.pid));
        DrawTextIn(dc, g_app.fontSmall, kColGreen, RECT{ 290, 102, 444, 122 }, line,
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    } else {
        DrawTextIn(dc, g_app.fontSmall, kColRed, RECT{ 290, 102, 444, 122 }, L"not running",
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    if (g_app.injected) {
        DrawTextIn(dc, g_app.fontBody, kColGreen, RECT{ 220, 134, 444, 154 }, L"Injected",
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    } else {
        DrawTextIn(dc, g_app.fontBody, kColText, RECT{ 220, 134, 444, 154 }, L"Not injected",
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    // Inject button
    COLORREF buttonColor = g_app.busy ? kColAccentDim : (g_app.hoverButton ? kColAccentHover : kColAccent);
    FillRoundRect(dc, g_app.injectRect.left, g_app.injectRect.top, g_app.injectRect.right,
        g_app.injectRect.bottom, 10, buttonColor);
    DrawTextIn(dc, g_app.fontButton, RGB(255, 255, 255), g_app.injectRect,
        g_app.busy ? L"Injecting..." : L"Inject", DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Error line
    if (!g_app.errorText.empty()) {
        DrawTextIn(dc, g_app.fontSmall, kColRed, RECT{ 22, 246, 458, 266 }, g_app.errorText.c_str(),
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // Big notification, bottom right
    if (g_app.injected) {
        RECT nr{ 200, 268, 460, 314 };
        SelectObject(dc, g_app.fontNotify);
        SIZE textSize{};
        GetTextExtentPoint32W(dc, L"Injected", 8, &textSize);
        DrawTextIn(dc, g_app.fontNotify, kColGreen, nr, L"Injected",
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        const int cx = nr.right - textSize.cx - 22;
        const int cy = (nr.top + nr.bottom) / 2;
        HBRUSH dot = CreateSolidBrush(kColGreen);
        HGDIOBJ oldBrush = SelectObject(dc, dot);
        HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, cx - 7, cy - 7, cx + 7, cy + 7);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(dot);
    }

    BitBlt(target, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

void Fail(HWND hwnd, const std::wstring& message) {
    g_app.errorText = message;
    InvalidateRect(hwnd, nullptr, FALSE);
    MessageBoxW(hwnd, message.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
}

void OnInject(HWND hwnd) {
    g_app.errorText.clear();
    g_app.injected = false;
    RefreshProcess();

    if (!g_app.processFound) {
        Fail(hwnd, L"FiveM game process is not running. Start FiveM and join a server first.");
        return;
    }

    g_app.busy = true;
    g_app.hoverButton = false;
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);

    std::wstring error;
    bool ok = InjectDll(g_app.pid, DllPath(), error);

    g_app.busy = false;
    if (ok) {
        g_app.injected = true;
        g_app.errorText.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
    } else {
        Fail(hwnd, error);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        CreateResources();
        RefreshProcess();
        SetTimer(hwnd, 1, 1000, nullptr);
        return 0;

    case WM_TIMER:
        RefreshProcess();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        Paint(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_MOUSEMOVE: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        bool over = PtInRect(&g_app.injectRect, pt) != FALSE;
        if (over != g_app.hoverButton) {
            g_app.hoverButton = over;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&track);
        return 0;
    }

    case WM_MOUSELEAVE:
        if (g_app.hoverButton) {
            g_app.hoverButton = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (!g_app.busy && PtInRect(&g_app.injectRect, pt)) {
            OnInject(hwnd);
        }
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && g_app.hoverButton) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        DestroyResources();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    SetProcessDPIAware();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT frame{ 0, 0, kClientW, kClientH };
    AdjustWindowRect(&frame, style, FALSE);
    const int winW = frame.right - frame.left;
    const int winH = frame.bottom - frame.top;
    const int x = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;

    HWND hwnd = CreateWindowExW(0, kClassName, kWindowTitle, style, x, y, winW, winH,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 1;

    ShowWindow(hwnd, showCommand);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
