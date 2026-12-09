#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winioctl.h>
#include <tlhelp32.h>
#include <cwchar>
#include <cstring>
#include <mutex>
#include <vector>
#include "process.hpp"
#include "debug_logger.hpp"

#pragma comment(lib, "psapi.lib")

namespace {

HANDLE    g_dev = INVALID_HANDLE_VALUE;
DWORD     g_pid = 0;
uintptr_t g_base = 0;
size_t    g_imgSize = 0;
std::mutex g_mtx;

constexpr DWORD  kIoctlBase = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS);
constexpr DWORD  kIoctlRead = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS);
constexpr size_t kChunk = 0x100000;
constexpr size_t kPage  = 0x1000;

struct Req { ULONG pid; ULONG pad; ULONGLONG addr; ULONGLONG size; ULONGLONG base; };

void DetachLocked() {
    if (g_dev != INVALID_HANDLE_VALUE) { CloseHandle(g_dev); g_dev = INVALID_HANDLE_VALUE; }
    g_pid = 0; g_base = 0; g_imgSize = 0;
}

bool OpenDevice() {
    if (g_dev != INVALID_HANDLE_VALUE) return true;
    g_dev = CreateFileW(L"\\\\.\\ValExt", GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (g_dev == INVALID_HANDLE_VALUE) {
        DebugLog("PROC dev_open_failed err=%lu", GetLastError());
        return false;
    }
    return true;
}

bool IoctlChunk(DWORD pid, uintptr_t addr, unsigned char* out, size_t n) {
    static thread_local std::vector<unsigned char> buf;
    buf.resize(sizeof(Req) + n);
    auto* r = reinterpret_cast<Req*>(buf.data());
    r->pid = pid; r->addr = addr; r->size = n; r->base = 0;
    DWORD got = 0;
    if (!DeviceIoControl(g_dev, kIoctlRead, buf.data(), (DWORD)sizeof(Req),
                         buf.data(), (DWORD)buf.size(), &got, nullptr))
        return false;
    std::memcpy(out, buf.data() + sizeof(Req), n);
    return true;
}

bool HRead(DWORD pid, uintptr_t addr, void* out, size_t size) {
    if (g_dev == INVALID_HANDLE_VALUE || !addr || !size) return false;
    auto* p = static_cast<unsigned char*>(out);
    while (size) {
        const size_t n = size > kChunk ? kChunk : size;
        if (!IoctlChunk(pid, addr, p, n)) {
            if (n <= kPage) return false;
            for (size_t off = 0; off < n; off += kPage) {
                const size_t pn = (n - off) > kPage ? kPage : (n - off);
                if (!IoctlChunk(pid, addr + off, p + off, pn)) std::memset(p + off, 0, pn);
            }
        }
        p += n; addr += n; size -= n;
    }
    return true;
}

size_t ImageSizeFromHeaders(DWORD pid, uintptr_t base) {
    unsigned short mz = 0;
    if (!HRead(pid, base, &mz, sizeof(mz)) || mz != 0x5A4D) return 0;
    int32_t lfanew = 0;
    if (!HRead(pid, base + 0x3C, &lfanew, sizeof(lfanew))) return 0;
    const uintptr_t nt = base + (uintptr_t)lfanew;
    unsigned long sig = 0;
    if (!HRead(pid, nt, &sig, sizeof(sig)) || sig != 0x00004550) return 0;
    uint32_t sizeOfImage = 0;
    if (!HRead(pid, nt + 0x50, &sizeOfImage, sizeof(sizeOfImage))) return 0;
    return sizeOfImage;
}

bool QueryBase(DWORD pid, uintptr_t& base) {
    Req r{};
    r.pid = pid;
    DWORD got = 0;
    if (!DeviceIoControl(g_dev, kIoctlBase, &r, sizeof(r), &r, sizeof(r), &got, nullptr)) return false;
    base = static_cast<uintptr_t>(r.base);
    return base != 0;
}

} // namespace

namespace Proc {

bool Attach(const wchar_t* exeName) {
    std::lock_guard<std::mutex> lk(g_mtx);
    DetachLocked();

    if (!OpenDevice()) return false;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    for (BOOL r = Process32FirstW(snap, &pe); r; r = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, exeName) == 0) { pid = pe.th32ProcessID; break; }
    }
    CloseHandle(snap);
    if (!pid) { DebugLog("PROC game_not_found"); return false; }

    uintptr_t base = 0;
    if (!QueryBase(pid, base)) { DebugLog("PROC base_query_failed pid=%lu", (unsigned long)pid); return false; }

    unsigned short mz = 0;
    if (!HRead(pid, base, &mz, sizeof(mz)) || mz != 0x5A4D) {
        DebugLog("PROC base_read_failed base=0x%llX", (unsigned long long)base);
        return false;
    }

    g_pid = pid;
    g_base = base;
    g_imgSize = ImageSizeFromHeaders(pid, base);
    DebugLog("PROC attached pid=%lu base=0x%llX size=0x%zX",
             (unsigned long)pid, (unsigned long long)g_base, g_imgSize);
    return true;
}

void Detach() {
    std::lock_guard<std::mutex> lk(g_mtx);
    DetachLocked();
}

bool Alive() {
    if (g_dev == INVALID_HANDLE_VALUE || !g_pid || !g_base) return false;
    unsigned short mz = 0;
    return HRead(g_pid, g_base, &mz, sizeof(mz)) && mz == 0x5A4D;
}

DWORD     Pid()       { return g_pid; }
uintptr_t Base()      { return g_base; }
size_t    ImageSize() { return g_imgSize; }

bool Read(uintptr_t addr, void* out, size_t size) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_pid) return false;
    return HRead(g_pid, addr, out, size);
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
