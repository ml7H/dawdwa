#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include "backend.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <windows.h>

#include "interception.h"

#ifndef MOUSEEVENTF_MOVE_NOCOALESCE
#define MOUSEEVENTF_MOVE_NOCOALESCE 0x2000
#endif

extern std::atomic<bool> g_Running;

namespace {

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
std::atomic<int>    g_backend{ 0 };
std::atomic<int>    g_dev{ 0 };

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

} // namespace

void InputBackendInit() {
    // 6/11 e sem aceleracao: delta 1:1 no caminho SendInput
    int mp[3] = { 0, 0, 0 };
    SystemParametersInfoW(SPI_SETMOUSE, 0, mp, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    SystemParametersInfoW(SPI_SETMOUSESPEED, 0, (PVOID)(INT_PTR)10, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);

    const int want = ConfigManager::getInstance().getCurrent().inputBackend;
    if (want == 1) {
        if (StartInterception()) { g_backend = 1; }
        else { g_backend = 0; DebugLog("BACKEND fallback_sendinput"); }
    } else {
        g_backend = 0;
    }
    DebugLog("BACKEND init mode=%d active=%s", want, InputBackendName());
}

bool InputBackendApply(int mode) {
    if (mode == 1) {
        if (StartInterception()) { g_backend = 1; return true; }
        g_backend = 0;
        return false;
    }
    g_backend = 0;
    return true;
}

int InputBackendActive() { return g_backend.load(); }

const char* InputBackendName() {
    return (g_backend.load() == 1) ? "interception" : "sendinput";
}

bool InputBackendSendMove(int dx, int dy) {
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
    g_drainRun = false;
    if (g_drain.joinable()) g_drain.join();
    if (g_ctx && p_destroy) { p_destroy(g_ctx); g_ctx = nullptr; }
    if (g_dll) { FreeLibrary(g_dll); g_dll = nullptr; }
    g_backend = 0;
}