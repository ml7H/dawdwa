#pragma once
#include <windows.h>
#include <TlHelp32.h>
#include <string>
#include <cstdint>

class c_memory {
public:
    HANDLE  proc{ nullptr };
    DWORD   pid{ 0 };
    uintptr_t base{ 0 };
mutable size_t mod_size{ 0 };
    std::wstring module_name;

    bool attach(const wchar_t* exe);
    void detach();

    template <typename T>
    T read(uintptr_t addr) const {
        T out{};
        if (!proc || !addr) return out;
        SIZE_T got = 0;
        ReadProcessMemory(proc, reinterpret_cast<LPCVOID>(addr), &out, sizeof(T), &got);
        return (got == sizeof(T)) ? out : T{};
    }

    bool read_buf(uintptr_t addr, void* buf, size_t size) const {
        SIZE_T got = 0;
        return proc && ReadProcessMemory(proc, reinterpret_cast<LPCVOID>(addr), buf, size, &got) && got == size;
    }

    template <typename T>
    bool write(uintptr_t addr, const T& val) const {
        SIZE_T put = 0;
        return proc && WriteProcessMemory(proc, reinterpret_cast<LPVOID>(addr), &val, sizeof(T), &put);
    }

    bool valid_ptr(uintptr_t p) const { return p > 0x10000 && p <= 0x7FFFFFFFFFFF; }
    uintptr_t module_base(const wchar_t* name) const;
};

