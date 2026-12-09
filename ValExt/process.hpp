#pragma once
#include <windows.h>
#include <cstdint>

namespace Proc {
    bool Attach(const wchar_t* exeName);
    void Detach();
    bool Alive();
    DWORD Pid();
    uintptr_t Base();
    size_t ImageSize();

    bool Read(uintptr_t addr, void* out, size_t size);

    template <typename T>
    bool ReadT(uintptr_t addr, T& out) { return Read(addr, &out, sizeof(T)); }

    uintptr_t Scan(const char* sig, uintptr_t start, size_t len);
    uintptr_t ScanModule(const char* sig);
    uintptr_t ResolveRip(uintptr_t at, int dispOff, int instrLen, int deref);
}