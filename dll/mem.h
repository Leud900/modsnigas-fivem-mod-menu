// Safe process-memory helpers for the in-process FiveM b3095 module.
// All reads go through ReadProcessMemory on the current process so a stale
// pointer from game state can never crash the overlay thread.
#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <windows.h>

namespace mem {

uintptr_t ModuleBase();
size_t ModuleSize();
bool Plausible(uintptr_t ptr);

// Appends one line to %TEMP%\modsnigas_log.txt (shared with the overlay log).
void Log(const char* fmt, ...);

template <typename T>
bool Read(uintptr_t addr, T& out) {
    if (!Plausible(addr)) return false;
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), &out, sizeof(T), &got)) {
        return false;
    }
    return got == sizeof(T);
}

template <typename T>
T ReadOr(uintptr_t addr, T fallback = T{}) {
    T value{};
    return Read(addr, value) ? value : fallback;
}

inline bool ReadBytes(uintptr_t addr, void* out, size_t size) {
    if (!Plausible(addr) || size == 0) return false;
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), out, size, &got)) {
        return false;
    }
    return got == size;
}

template <typename T>
bool ReadArray(uintptr_t addr, T* out, size_t bytes) {
    return ReadBytes(addr, out, bytes);
}

// Writes data: direct store when the page is already writable, otherwise
// temporarily lifts the page protection (needed for code patches).
template <typename T>
bool Write(uintptr_t addr, const T& value) {
    if (!Plausible(addr) || sizeof(T) == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;

    const DWORD prot = mbi.Protect & 0xFF;
    if (prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
        prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY) {
        std::memcpy(reinterpret_cast<void*>(addr), &value, sizeof(T));
        return true;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), sizeof(T), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), &value, sizeof(T));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), sizeof(T), oldProtect, &ignored);
    return true;
}

inline bool WriteBytes(uintptr_t addr, const void* data, size_t size) {
    if (!Plausible(addr) || size == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;

    const DWORD prot = mbi.Protect & 0xFF;
    if (prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
        prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY) {
        std::memcpy(reinterpret_cast<void*>(addr), data, size);
        return true;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), size, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), data, size);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), size, oldProtect, &ignored);
    return true;
}

// Allocates an RWX page within +/-2GB of `target` so a 5-byte E9 can reach it.
void* NearAlloc(uintptr_t target, size_t size);

} // namespace mem
