#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <psapi.h>
#include "process.hpp"
#include "debug_logger.hpp"
#include <vector>

#pragma comment(lib, "psapi.lib")

namespace {

HANDLE    g_h = nullptr;
DWORD     g_pid = 0;
uintptr_t g_base = 0;
size_t    g_imgSize = 0;

using NtRVM_t = NTSTATUS(NTAPI*)(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
using NtQSI_t = NTSTATUS(NTAPI*)(ULONG, PVOID, ULONG, PULONG);

NtRVM_t pNtRead = nullptr;
NtQSI_t pNtQuerySystemInformation = nullptr;

struct HandleEntry {
    ULONG_PTR Object;
    ULONG_PTR UniqueProcessId;
    ULONG_PTR HandleValue;
    ULONG     GrantedAccess;
    USHORT    CreatorBackTraceIndex;
    USHORT    ObjectTypeIndex;
    ULONG     HandleAttributes;
    ULONG     Reserved;
};

struct HandleInfoEx {
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    HandleEntry Entries[1];
};

bool OpenViaDuplicate(DWORD pid) {
    if (!pNtQuerySystemInformation) return false;

    ULONG size = 1 << 20;
    std::vector<unsigned char> buf;
    NTSTATUS st = 0;
    for (int i = 0; i < 8; ++i) {
        buf.resize(size);
        st = pNtQuerySystemInformation(64, buf.data(), size, &size);
        if (st == 0) break;
        size *= 2;
    }
    if (st != 0) return false;

    const auto* info = reinterpret_cast<const HandleInfoEx*>(buf.data());
    const ULONG_PTR count = info->NumberOfHandles;

    for (ULONG_PTR i = 0; i < count; ++i) {
        const HandleEntry& e = info->Entries[i];
        if (e.UniqueProcessId != pid) continue;
        if (e.ObjectTypeIndex != 7) continue;

        HANDLE owner = OpenProcess(PROCESS_DUP_HANDLE, FALSE, (DWORD)e.UniqueProcessId);
        if (!owner) continue;

        HANDLE dup = nullptr;
        const BOOL ok = DuplicateHandle(owner, (HANDLE)e.HandleValue, GetCurrentProcess(),
                                        &dup, PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, 0);
        CloseHandle(owner);

        if (ok && dup) {
            SIZE_T got = 0;
            unsigned char probe[8];
            if (pNtRead && pNtRead(dup, probe, probe, 8, &got) == 0) {
                g_h = dup;
                DebugLog("PROC handle_dup access=0x%lX", (unsigned long)e.GrantedAccess);
                return true;
            }
            CloseHandle(dup);
        }
    }
    return false;
}

bool ReadModuleInfo() {
    HMODULE mods[1024];
    DWORD need = 0;
    if (!EnumProcessModulesEx(g_h, mods, sizeof(mods), &need, LIST_MODULES_64BIT)) return false;
    g_base = (uintptr_t)mods[0];

    MODULEINFO mi{};
    if (!GetModuleInformation(g_h, mods[0], &mi, sizeof(mi))) return false;
    g_imgSize = mi.SizeOfImage;
    return g_base && g_imgSize;
}
}

namespace Proc {

bool Attach(const wchar_t* exeName) {
    Detach();

    if (!pNtRead) {
        HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        if (nt) {
            pNtRead = (NtRVM_t)GetProcAddress(nt, "NtReadVirtualMemory");
            pNtQuerySystemInformation = (NtQSI_t)GetProcAddress(nt, "NtQuerySystemInformation");
        }
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (!pid) return false;

    g_pid = pid;

    g_h = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_h) g_h = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);

    if (g_h) {
        unsigned char probe[8];
        SIZE_T got = 0;
        const bool readable = pNtRead && pNtRead(g_h, (PVOID)g_base, probe, 8, &got) == 0;
        if (!readable) {
            DebugLog("PROC direct_open_stripped");
            CloseHandle(g_h);
            g_h = nullptr;
        }
    }

    if (!g_h && !OpenViaDuplicate(pid)) {
        DebugLog("PROC all_open_methods_failed pid=%lu", (unsigned long)pid);
        return false;
    }

    if (!ReadModuleInfo()) { Detach(); return false; }

    DebugLog("PROC attached pid=%lu base=0x%llX size=0x%zX",
             (unsigned long)pid, (unsigned long long)g_base, g_imgSize);
    return true;
}

void Detach() {
    if (g_h) { CloseHandle(g_h); g_h = nullptr; }
    g_pid = 0; g_base = 0; g_imgSize = 0;
}

bool Alive() {
    if (!g_h) return false;
    DWORD code = 0;
    if (!GetExitCodeProcess(g_h, &code)) return false;
    return code == STILL_ACTIVE;
}

DWORD     Pid()       { return g_pid; }
uintptr_t Base()      { return g_base; }
size_t    ImageSize() { return g_imgSize; }

bool Read(uintptr_t addr, void* out, size_t size) {
    if (!g_h || !addr || !size) return false;
    SIZE_T got = 0;
    if (pNtRead) return pNtRead(g_h, (PVOID)addr, out, size, &got) == 0 && got == size;
    return ReadProcessMemory(g_h, (LPCVOID)addr, out, size, &got) && got == size;
}

static bool ParseByte(const char*& p, int& val, bool& wild) {
    while (*p == ' ') ++p;
    if (!*p) return false;
    if (*p == '?') { wild = true; while (*p == '?') ++p; return true; }
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    const int hi = hex(p[0]);
    if (hi < 0) return false;
    const int lo = hex(p[1]);
    if (lo < 0) return false;
    val = (hi << 4) | lo;
    wild = false;
    p += 2;
    return true;
}

uintptr_t Scan(const char* sig, uintptr_t start, size_t len) {
    if (!sig || !start || len < 16) return 0;

    struct Byte { unsigned char v; bool wild; };
    static thread_local std::vector<Byte> pat;
    pat.clear();

    const char* p = sig;
    for (;;) {
        int v = 0; bool w = false;
        if (!ParseByte(p, v, w)) break;
        pat.push_back({ (unsigned char)v, w });
    }
    if (pat.size() < 4) return 0;

    std::vector<unsigned char> buf(len);
    if (!Read(start, buf.data(), len)) return 0;

    const size_t n = pat.size();
    const size_t last = len - n;
    for (size_t i = 0; i <= last; ++i) {
        size_t k = 0;
        for (; k < n; ++k) if (!pat[k].wild && buf[i + k] != pat[k].v) break;
        if (k == n) return start + i;
    }
    return 0;
}

uintptr_t ScanModule(const char* sig) {
    if (!g_base || !g_imgSize) return 0;
    return Scan(sig, g_base, g_imgSize);
}

uintptr_t ResolveRip(uintptr_t at, int dispOff, int instrLen, int deref) {
    int32_t rel = 0;
    if (!ReadT(at + dispOff, rel)) return 0;
    uintptr_t addr = at + instrLen + (intptr_t)rel;
    for (int i = 0; i < deref; ++i) {
        uintptr_t next = 0;
        if (!ReadT(addr, next)) return 0;
        addr = next;
    }
    return addr;
}
}