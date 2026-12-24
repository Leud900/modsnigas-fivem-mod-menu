// Implementation of the guarded memory layer and shared temp-file log.
#include "mem.h"

#include <cstdarg>
#include <cstdio>
#include <string>

namespace mem {

uintptr_t ModuleBase() {
    return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

size_t ModuleSize() {
    const uintptr_t base = ModuleBase();
    if (!base) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    return static_cast<size_t>(nt->OptionalHeader.SizeOfImage);
}

bool Plausible(uintptr_t ptr) {
    // User-mode canonical range, excluding the low null page and the
    // 0xCCCC... poison pattern the game uses for freed objects.
    return ptr >= 0x10000ull && ptr <= 0x7FFFFFFFFFFFull && ptr < 0xCCCCCCCCCCCCCCull;
}

void Log(const char* fmt, ...) {
    char message[768];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[900];
    const int len = snprintf(line, sizeof(line), "[%02d:%02d:%02d] %s\r\n",
        st.wHour, st.wMinute, st.wSecond, message);
    if (len <= 0) return;

    wchar_t tempPath[MAX_PATH]{};
    const DWORD n = GetTempPathW(MAX_PATH, tempPath);
    if (n == 0) return;
    std::wstring path(tempPath, n);
    path += L"modsnigas_log.txt";

    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, line, static_cast<DWORD>(strnlen(line, sizeof(line))), &written, nullptr);
    CloseHandle(file);
}

void* NearAlloc(uintptr_t target, size_t size) {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const uintptr_t granularity = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    const size_t allocSize = (size + granularity - 1) & ~(granularity - 1);
    const uintptr_t lowLimit = 0x10000ull;
    const uintptr_t highLimit = 0x7FFFFFFF0000ull;

    // Search outwards from the target in allocation-granularity steps so the
    // cave is reachable by a signed 32-bit relative jump.
    const uintptr_t maxDistance = 0x70000000ull;
    const uintptr_t start = target & ~(granularity - 1);

    for (uintptr_t offset = granularity; offset <= maxDistance; offset += granularity) {
        for (int dir = 0; dir < 2; ++dir) {
            uintptr_t candidate = dir == 0 ? start - offset : start + offset;
            if (candidate < lowLimit || candidate > highLimit) continue;

            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(candidate), &mbi, sizeof(mbi)) == 0) continue;
            if (mbi.State != MEM_FREE) continue;
            if (mbi.RegionSize < allocSize) continue;

            void* allocated = VirtualAlloc(reinterpret_cast<void*>(candidate), allocSize,
                MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!allocated) continue;

            const intptr_t delta = reinterpret_cast<intptr_t>(allocated) -
                static_cast<intptr_t>(target + 5);
            if (delta >= -0x7FFF0000ll && delta <= 0x7FFF0000ll) {
                return allocated;
            }
            // Out of rel32 range (should not happen with maxDistance): keep it
            // out of the way and continue searching.
            VirtualFree(allocated, 0, MEM_RELEASE);
        }
    }

    // Fallback: anywhere Windows wants to place it. Callers verify the rel32
    // distance before patching, so this is only a last resort.
    return VirtualAlloc(nullptr, allocSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
}

} // namespace mem
