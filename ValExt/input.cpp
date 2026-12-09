#include "input.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <windows.h>

extern std::atomic<bool> g_Running;

static HHOOK             g_Hook   = nullptr;
static std::atomic<bool> g_Held{ false };
static std::atomic<bool> g_Toggle{ false };
static std::atomic<int>  g_Bind{ 0 };

bool InputHeld()             { return g_Held.load(); }
bool InputToggleState()      { return g_Toggle.load(); }
void InputToggleSet(bool v)  { g_Toggle = v; }
void InputToggleFlip()       { g_Toggle = !g_Toggle.load(); }

bool InputTakeBind(int& button) {
    const int b = g_Bind.exchange(0);
    if (!b) return false;
    button = b;
    return true;
}

static bool IsAimButton(int btn) {
    const int k = ConfigManager::getInstance().getCurrent().activationKey;
    return (btn == 1 && k == VK_XBUTTON1) || (btn == 2 && k == VK_XBUTTON2);
}

static LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        const int btn  = (HIWORD(ms->mouseData) == XBUTTON1) ? 1 : 2;

        if (wParam == WM_XBUTTONDOWN) {
            DebugLog("INPUT event=down button=%d", btn);
            if (ConfigManager::getInstance().getCurrent().captureBind) g_Bind.store(btn);
            if (IsAimButton(btn)) {
                g_Held = true;
                if (ConfigManager::getInstance().getCurrent().toggleMode) g_Toggle = !g_Toggle.load();
            }
        } else if (wParam == WM_XBUTTONUP) {
            DebugLog("INPUT event=up button=%d", btn);
            if (IsAimButton(btn)) g_Held = false;
        }
    }
    return CallNextHookEx(g_Hook, nCode, wParam, lParam);
}

void InputThread() {
    g_Hook = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(nullptr), 0);
    DebugLog("HOOK created=%d error=%lu", g_Hook ? 1 : 0,
             static_cast<unsigned long>(GetLastError()));
    MSG msg;
    while (g_Running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (g_Hook) { UnhookWindowsHookEx(g_Hook); g_Hook = nullptr; }
}
