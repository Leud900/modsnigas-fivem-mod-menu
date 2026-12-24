// modsnigas.dll entry point.
// Starts the overlay hook on a worker thread (DllMain itself does no loading).
#include <windows.h>
#include "overlay.h"

namespace {

DWORD WINAPI StartupThread(LPVOID) {
    Overlay_Start();
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, StartupThread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
