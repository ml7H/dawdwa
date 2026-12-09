#define _WIN32_WINNT 0x0A00
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "backend.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <windows.h>

#include "interception.h"

#ifndef MOUSEEVENTF_MOVE_NOCOALESCE
#define MOUSEEVENTF_MOVE_NOCOALESCE 0x2000
#endif

// MouClassInputInjection: injecao na classe de driver, sem driver de terceiros
#ifndef IOCTL_MOUSE_INSERT_DATA
#define IOCTL_MOUSE_INSERT_DATA 0x000F0000
#endif
#ifndef MOUSE_MOVE_RELATIVE
#define MOUSE_MOVE_RELATIVE 0x0001
#endif

extern std::atomic<bool> g_Running;

namespace {

struct MouseInj {
    USHORT UnitId;
    USHORT Flags;
    union { ULONG Buttons; struct { USHORT ButtonFlags; USHORT ButtonData; }; };
    union { ULONG RawButtons; LONG LastX; };
    union { ULONG RawButtons2; LONG LastY; };
    ULONG  ExtraInformation;
};

std::atomic<int> g_backend{ 0 };

using CreateCtxFn   = InterceptionContext (*)();
using DestroyCtxFn  = void (*)(InterceptionContext);
using SetFilterFn   = void (*)(InterceptionContext, InterceptionPredicate, InterceptionFilter);
using IsMouseFn     = InterceptionPredicate;
using WaitTimeoutFn = InterceptionDevice (*)(InterceptionContext, unsigned int);
using ReceiveFn     = int (*)(InterceptionContext, InterceptionDevice, InterceptionStroke*, unsigned int);
using SendFn        = int (*)(InterceptionContext, InterceptionDevice, const InterceptionStroke*, unsigned int);

HMODULE g_dll = nullptr;
CreateCtxFn   p_create = nullptr;
DestroyCtxFn  p_destroy = nullptr;
SetFilterFn   p_setFilter = nullptr;
IsMouseFn     p_isMouse = nullptr;
WaitTimeoutFn p_waitTimeout = nullptr;
ReceiveFn     p_receive = nullptr;
SendFn        p_send = nullptr;

InterceptionContext g_ctx = nullptr;
std::thread         g_drain;
std::atomic<bool>   g_drainRun{ false };
std::atomic<int>    g_dev{ 0 };

constexpr int kMaxSlots = 8;
HANDLE g_mc[kMaxSlots] = {};
int    g_mcCount = 0;
int    g_mcIdx   = 0;

// drena o contexto: sem isso o mouse fisico congela
void DrainProc() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    InterceptionStroke stroke;
    while (g_drainRun.load(std::memory_order_relaxed)) {
        const InterceptionDevice dev = p_waitTimeout(g_ctx, 25);
        if (dev == 0) continue;
        if (p_isMouse(dev) && g_dev.load() == 0)
            g_dev = dev - INTERCEPTION_MOUSE(0);
        if (p_receive(g_ctx, dev, &stroke, 1) > 0)
            p_send(g_ctx, dev, &stroke, 1);
    }
}

bool LoadSdk() {
    if (g_dll) return true;
    g_dll = LoadLibraryW(L"interception.dll");
    if (!g_dll) { DebugLog("BACKEND dll_missing err=%lu", GetLastError()); return false; }

    p_create      = (CreateCtxFn)GetProcAddress(g_dll, "interception_create_context");
    p_destroy     = (DestroyCtxFn)GetProcAddress(g_dll, "interception_destroy_context");
    p_setFilter   = (SetFilterFn)GetProcAddress(g_dll, "interception_set_filter");
    p_isMouse     = (IsMouseFn)GetProcAddress(g_dll, "interception_is_mouse");
    p_waitTimeout = (WaitTimeoutFn)GetProcAddress(g_dll, "interception_wait_with_timeout");
    p_receive     = (ReceiveFn)GetProcAddress(g_dll, "interception_receive");
    p_send        = (SendFn)GetProcAddress(g_dll, "interception_send");

    if (!p_create || !p_destroy || !p_setFilter || !p_isMouse ||
        !p_waitTimeout || !p_receive || !p_send) {
        DebugLog("BACKEND dll_bad_exports");
        FreeLibrary(g_dll); g_dll = nullptr;
        return false;
    }
    return true;
}

bool ProbeDevice() {
    for (int i = 0; i < 10; ++i) {
        InterceptionMouseStroke s{};
        s.flags = INTERCEPTION_MOUSE_MOVE_RELATIVE;
        if (p_send(g_ctx, INTERCEPTION_MOUSE(i), (const InterceptionStroke*)&s, 1) > 0) {
            g_dev = i;
            return true;
        }
        DebugLog("BACKEND probe dev=%d err=%lu", i, static_cast<unsigned long>(GetLastError()));
    }
    return false;
}

void StopInterception() {
    g_drainRun = false;
    if (g_drain.joinable()) g_drain.join();
    if (g_ctx && p_destroy) { p_destroy(g_ctx); g_ctx = nullptr; }
    if (g_dll) { FreeLibrary(g_dll); g_dll = nullptr; }
}

bool StartInterception() {
    if (g_ctx) return true;
    if (!LoadSdk()) return false;

    g_ctx = p_create();
    if (!g_ctx) { DebugLog("BACKEND driver_not_loaded"); return false; }

    p_setFilter(g_ctx, (InterceptionPredicate)p_isMouse, INTERCEPTION_FILTER_MOUSE_MOVE);
    g_drainRun = true;
    g_drain = std::thread(DrainProc);

    if (!ProbeDevice()) {
        DebugLog("BACKEND probe_failed");
        return false;
    }
    DebugLog("BACKEND interception_started dev=%d", g_dev.load());
    return true;
}

void CloseMouClass() {
    for (int i = 0; i < g_mcCount; ++i) if (g_mc[i]) CloseHandle(g_mc[i]);
    for (int i = 0; i < kMaxSlots; ++i) g_mc[i] = nullptr;
    g_mcCount = 0;
    g_mcIdx = 0;
}

bool SendMouClass(int dx, int dy) {
    if (g_mcCount == 0) return false;
    MouseInj m{};
    m.Flags = MOUSE_MOVE_RELATIVE;
    m.LastX = dx;
    m.LastY = dy;
    DWORD ret = 0;
    while (g_mcIdx < g_mcCount) {
        if (DeviceIoControl(g_mc[g_mcIdx], IOCTL_MOUSE_INSERT_DATA, &m, sizeof(m), nullptr, 0, &ret, nullptr))
            return true;
        ++g_mcIdx;
    }
    return false;
}

bool StartMouClass() {
    if (g_mcCount > 0) return true;
    for (int i = 0; i < kMaxSlots; ++i) {
        wchar_t path[64];
        swprintf_s(path, L"\\\\.\\MouClassInputInjection\\%d", i);
        HANDLE h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) g_mc[g_mcCount++] = h;
    }
    if (g_mcCount == 0) {
        DebugLog("BACKEND mouclass_no_slot err=%lu", static_cast<unsigned long>(GetLastError()));
        return false;
    }
    if (!SendMouClass(1, 0)) {
        DebugLog("BACKEND mouclass_probe_failed slots=%d", g_mcCount);
        CloseMouClass();
        return false;
    }
    SendMouClass(-1, 0);
    DebugLog("BACKEND mouclass_started slots=%d idx=%d", g_mcCount, g_mcIdx);
    return true;
}

} // namespace

void InputBackendInit() {
    // 6/11 e sem aceleracao: delta 1:1 no caminho SendInput
    int mp[3] = { 0, 0, 0 };
    SystemParametersInfoW(SPI_SETMOUSE, 0, mp, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETMOUSESPEED, 0, (PVOID)(INT_PTR)10, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);

    const int want = ConfigManager::getInstance().getCurrent().inputBackend;
    g_backend = 0;
    if (want == 2) {
        if (StartMouClass()) g_backend = 2;
        else DebugLog("BACKEND fallback_sendinput");
    } else if (want == 1) {
        if (StartInterception()) g_backend = 1;
        else DebugLog("BACKEND fallback_sendinput");
    }
    DebugLog("BACKEND init mode=%d active=%s", want, InputBackendName());
}

bool InputBackendApply(int mode) {
    if (mode == InputBackendActive()) return true;
    if (mode == 2) {
        StopInterception();
        if (StartMouClass()) { g_backend = 2; return true; }
        g_backend = 0;
        return false;
    }
    if (mode == 1) {
        CloseMouClass();
        if (StartInterception()) { g_backend = 1; return true; }
        g_backend = 0;
        return false;
    }
    StopInterception();
    CloseMouClass();
    g_backend = 0;
    return true;
}

int InputBackendActive() { return g_backend.load(); }

const char* InputBackendName() {
    switch (g_backend.load()) {
        case 2:  return "mouclass";
        case 1:  return "interception";
        default: return "sendinput";
    }
}

bool InputBackendSendMove(int dx, int dy) {
    if (g_backend.load() == 2) {
        if (SendMouClass(dx, dy)) return true;
    }
    if (g_backend.load() == 1 && g_ctx && p_send) {
        InterceptionMouseStroke s{};
        s.flags = INTERCEPTION_MOUSE_MOVE_RELATIVE;
        s.x = static_cast<decltype(s.x)>(dx);
        s.y = static_cast<decltype(s.y)>(dy);
        if (p_send(g_ctx, INTERCEPTION_MOUSE(g_dev.load()), (const InterceptionStroke*)&s, 1) > 0)
            return true;
    }

    INPUT in{};
    in.type       = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_MOVE_NOCOALESCE;
    in.mi.dx      = dx;
    in.mi.dy      = dy;
    return SendInput(1, &in, static_cast<UINT>(sizeof(INPUT))) == 1;
}

void InputBackendShutdown() {
    StopInterception();
    CloseMouClass();
    g_backend = 0;
}