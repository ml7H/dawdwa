#pragma once
#include "shared.hpp"

class Memory {
    HANDLE hProcess;
public:
    bool Attach(const char* processName);
    template <typename T> T Read(uintptr_t address) {
        T buffer{};
        ReadProcessMemory(hProcess, (LPCVOID)address, &buffer, sizeof(T), NULL);
        return buffer;
    }
};
