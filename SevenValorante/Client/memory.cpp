#include "memory.hpp"
#include <TlHelp32.h>

bool Memory::Attach(const char* processName) {
    PROCESSENTRY32 pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32);
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) return false;

    if (Process32First(hSnapshot, &pe32)) {
        do {
            if (strstr(pe32.szExeFile, processName)) {
                hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pe32.th32ProcessID);
                CloseHandle(hSnapshot);
                return hProcess != NULL;
            }
        } while (Process32Next(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
    return false;
}
