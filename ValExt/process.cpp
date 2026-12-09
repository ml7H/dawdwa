#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <mutex>
#include <vector>
#include "process.hpp"
#include "debug_logger.hpp"

#pragma comment(lib, "psapi.lib")

namespace {

HANDLE    g_h = nullptr;
DWORD     g_pid = 0;
uintptr_t g_base = 0;
size_t    g_imgSize = 0;
std::mutex g_mtx;

using NtRVM_t = NTSTATUS(NTAPI*)(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
using NtQSI_t = NTSTATUS(NTAPI*)(ULONG, PVOID, ULONG, PULONG);
using NtQIP_t = NTSTATUS(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
using NtQVM_t = NTSTATUS(NTAPI*)(HANDLE, PVOID, ULONG, PVOID, SIZE_T, PSIZE_T);
using NtQO_t  = NTSTATUS(NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);

NtRVM_t pNtRead = nullptr;
NtQSI_t pNtQuerySystemInformation = nullptr;
NtQIP_t pNtQueryInformationProcess = nullptr;
NtQVM_t pNtQueryVirtualMemory = nullptr;
NtQO_t  pNtQueryObject = nullptr;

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

struct ObjTypeInfo {
    UNICODE_STRING TypeName;
    ULONG TotalNumberOfObjects, TotalNumberOfHandles, TotalPagedPoolUsage, TotalNonPagedPoolUsage;
    ULONG TotalNamePoolUsage, TotalHandleTableUsage;
    ULONG HighWaterNumberOfObjects, HighWaterNumberOfHandles;
    ULONG HighWaterPagedPoolUsage, HighWaterNonPagedPoolUsage;
    ULONG HighWaterNamePoolUsage, HighWaterHandleTableUsage;
    ULONG InvalidAttributes;
    GENERIC_MAPPING GenericMapping;
    ULONG ValidAccessMask;
    BOOLEAN SecurityRequired, MaintainHandleCount;
    UCHAR TypeIndex;
    CHAR ReservedByte;
    ULONG PoolType, DefaultPagedPoolCharge, DefaultNonPagedPoolCharge;
};

void DetachLocked() {
    if (g_h) { CloseHandle(g_h); g_h = nullptr; }
    g_pid = 0; g_base = 0; g_imgSize = 0;
}

bool HRead(HANDLE h, uintptr_t addr, void* out, size_t n) {
    if (!h || !addr || !n || !pNtRead) return false;
    SIZE_T got = 0;
    return pNtRead(h, (PVOID)addr, out, n, &got) == 0 && got == n;
}

size_t ImageSizeFromHeaders(HANDLE h, uintptr_t base) {
    unsigned short mz = 0;
    if (!HRead(h, base, &mz, sizeof(mz)) || mz != 0x5A4D) return 0;
    int32_t lfanew = 0;
    if (!HRead(h, base + 0x3C, &lfanew, sizeof(lfanew))) return 0;
    const uintptr_t nt = base + (uintptr_t)lfanew;
    unsigned long sig = 0;
    if (!HRead(h, nt, &sig, sizeof(sig)) || sig != 0x00004550) return 0;
    uint32_t sizeOfImage = 0;
    if (!HRead(h, nt + 0x50, &sizeOfImage, sizeof(sizeOfImage))) return 0;
    return sizeOfImage;
}

// indice do tipo "Process" resolvido em runtime (nao chumbar 7)
ULONG ProcessTypeIndex() {
    if (!pNtQueryObject) return 0;
    unsigned char buf[2048];
    ULONG ret = 0;
    if (pNtQueryObject(GetCurrentProcess(), 2, buf, sizeof(buf), &ret) != 0) return 0;
    const auto* ti = reinterpret_cast<const ObjTypeInfo*>(buf);
    return ti->TypeIndex;
}

// base pelo PEB; exige que o handle seja do pid alvo
bool BaseFromHandle(HANDLE h, DWORD pid, uintptr_t& base, size_t& size, NTSTATUS& st) {
    if (!h || !pNtQueryInformationProcess || !pNtRead) return false;

    PROCESS_BASIC_INFORMATION pbi{};
    ULONG ret = 0;
    st = pNtQueryInformationProcess(h, 0, &pbi, sizeof(pbi), &ret);
    if (st != 0 || !pbi.PebBaseAddress) return false;
    if (pbi.UniqueProcessId != (ULONG_PTR)pid) return false; // handle de outro processo

    uintptr_t img = 0;
    SIZE_T rgot = 0;
    st = pNtRead(h, (PVOID)((uintptr_t)pbi.PebBaseAddress + 0x10), &img, sizeof(img), &rgot);
    if (st != 0 || !img || img < 0x10000) return false;

    unsigned short mz = 0;
    if (!HRead(h, img, &mz, sizeof(mz)) || mz != 0x5A4D) return false;

    size = ImageSizeFromHeaders(h, img);
    if (!size && pNtQueryVirtualMemory) {
        MEMORY_BASIC_INFORMATION mbi{};
        SIZE_T got = 0;
        if (pNtQueryVirtualMemory(h, (PVOID)img, 0, &mbi, sizeof(mbi), &got) == 0)
            size = mbi.RegionSize;
    }
    base = img;
    return true;
}

bool BaseFromSnapshot(DWORD pid, uintptr_t& base, size_t& size) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (s != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me{};
        me.dwSize = sizeof(me);
        bool ok = false;
        for (BOOL r = Module32FirstW(s, &me); r; r = Module32NextW(s, &me)) {
            if (_wcsicmp(me.szModule, L"VALORANT-Win64-Shipping.exe") == 0) {
                base = (uintptr_t)me.modBaseAddr;
                size = me.modBaseSize;
                ok = true;
                break;
            }
        }
        CloseHandle(s);
        if (ok) return true;
    }

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    HMODULE mods[256];
    DWORD need = 0;
    bool ok = false;
    if (EnumProcessModulesEx(h, mods, sizeof(mods), &need, LIST_MODULES_64BIT)) {
        MODULEINFO mi{};
        if (GetModuleInformation(h, mods[0], &mi, sizeof(mi)) && mi.lpBaseOfDll) {
            base = (uintptr_t)mi.lpBaseOfDll;
            size = mi.SizeOfImage;
            ok = true;
        }
    }
    CloseHandle(h);
    return ok;
}

bool OpenViaDuplicate(DWORD pid, uintptr_t& base, size_t& size) {
    if (!pNtQuerySystemInformation) return false;

    const ULONG typeIdx = ProcessTypeIndex();
    DebugLog("PROC dup_type_index=%lu", (unsigned long)typeIdx);

    ULONG bufSize = 1 << 20;
    std::vector<unsigned char> buf;
    NTSTATUS st = 0;
    for (int i = 0; i < 8; ++i) {
        buf.resize(bufSize);
        st = pNtQuerySystemInformation(64, buf.data(), bufSize, &bufSize);
        if (st == 0) break;
        bufSize *= 2;
    }
    if (st != 0) { DebugLog("PROC dup_query_failed st=0x%lX", (unsigned long)st); return false; }

    const auto* info = reinterpret_cast<const HandleInfoEx*>(buf.data());
    const DWORD self = GetCurrentProcessId();
    unsigned tries = 0, dups = 0, denied = 0, wrongPid = 0, noRead = 0, accden = 0, invh = 0, pidmis = 0, other = 0;

    for (ULONG_PTR i = 0; i < info->NumberOfHandles; ++i) {
        const HandleEntry& e = info->Entries[i];
        if (typeIdx && e.ObjectTypeIndex != typeIdx) continue;
        if ((e.GrantedAccess & PROCESS_VM_READ) == 0) { ++noRead; continue; }
        if (e.UniqueProcessId == self) continue;
        if (++tries > 20000) break;

        HANDLE owner = OpenProcess(PROCESS_DUP_HANDLE, FALSE, (DWORD)e.UniqueProcessId);
        if (!owner) { ++denied; continue; }

        HANDLE dup = nullptr;
        const BOOL ok = DuplicateHandle(owner, (HANDLE)e.HandleValue, GetCurrentProcess(),
                                        &dup, 0, FALSE, 0);
        CloseHandle(owner);
        if (!ok || !dup) { ++denied; continue; }
        ++dups;

        NTSTATUS bst = 0;
        uintptr_t b = 0;
        size_t s = 0;
        if (BaseFromHandle(dup, pid, b, s, bst)) {
            DebugLog("PROC handle_dup access=0x%lX from_pid=%lu",
                     (unsigned long)e.GrantedAccess, (unsigned long)e.UniqueProcessId);
            base = b;
            size = s;
            g_h = dup;
            return true;
        }
        if (bst == 0xC0000022) ++accden;
        else if (bst == 0xC0000008) ++invh;
        else if (bst == 0) ++pidmis;
        else ++other;
        if ((DWORD)e.UniqueProcessId == pid || dups <= 4)
            DebugLog("PROC probe owner=%lu access=0x%lX st=0x%lX",
                     (unsigned long)e.UniqueProcessId, (unsigned long)e.GrantedAccess, (unsigned long)bst);
        CloseHandle(dup);
    }

    DebugLog("PROC dup_exhausted tries=%u dups=%u denied=%u noread=%u accden=%u invh=%u pidmis=%u other=%u",
             tries, dups, denied, noRead, accden, invh, pidmis, other);
    return false;
}
}

namespace Proc {

bool Attach(const wchar_t* exeName) {
    std::lock_guard<std::mutex> lk(g_mtx);
    DetachLocked();

    if (!pNtRead) {
        HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        if (!nt) return false;
        pNtRead                    = (NtRVM_t)GetProcAddress(nt, "NtReadVirtualMemory");
        pNtQuerySystemInformation  = (NtQSI_t)GetProcAddress(nt, "NtQuerySystemInformation");
        pNtQueryInformationProcess = (NtQIP_t)GetProcAddress(nt, "NtQueryInformationProcess");
        pNtQueryVirtualMemory      = (NtQVM_t)GetProcAddress(nt, "NtQueryVirtualMemory");
        pNtQueryObject             = (NtQO_t)GetProcAddress(nt, "NtQueryObject");
    }
    if (!pNtRead || !pNtQueryInformationProcess) return false;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    for (BOOL r = Process32FirstW(snap, &pe); r; r = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, exeName) == 0) { pid = pe.th32ProcessID; break; }
    }
    CloseHandle(snap);
    if (!pid) return false;

    g_pid = pid;

    uintptr_t base = 0;
    size_t size = 0;

    HANDLE direct = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!direct) {
        const DWORD e1 = GetLastError();
        direct = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!direct) DebugLog("PROC open_failed err=%lu/%lu", (unsigned long)e1, (unsigned long)GetLastError());
    }

    if (direct) {
        NTSTATUS st = 0;
        if (BaseFromHandle(direct, pid, base, size, st)) g_h = direct;
        else DebugLog("PROC direct_stripped st=0x%lX", (unsigned long)st);
    }

    if (!base && !OpenViaDuplicate(pid, base, size)) {
        uintptr_t b2 = 0;
        size_t s2 = 0;
        if (BaseFromSnapshot(pid, b2, s2) && direct) {
            unsigned short mz = 0;
            if (HRead(direct, b2, &mz, sizeof(mz)) && mz == 0x5A4D) {
                base = b2;
                size = s2;
                g_h = direct;
            }
        }
    }

    if (!base) {
        DebugLog("PROC base_unresolved pid=%lu", (unsigned long)pid);
        if (direct && g_h != direct) CloseHandle(direct);
        g_pid = 0;
        return false;
    }

    if (direct && g_h != direct) CloseHandle(direct);

    g_base = base;
    g_imgSize = size;
    DebugLog("PROC attached pid=%lu base=0x%llX size=0x%zX",
             (unsigned long)pid, (unsigned long long)g_base, g_imgSize);
    return true;
}

void Detach() {
    std::lock_guard<std::mutex> lk(g_mtx);
    DetachLocked();
}

bool Alive() {
    if (!g_h) return false;
    DWORD code = 0;
    if (!GetExitCodeProcess(g_h, &code)) return true;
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