#include <windows.h>
#include "../Common/shared.hpp"

class DriverInterface {
    HANDLE hDriver;
public:
    DriverInterface() {
        hDriver = CreateFileA("\\\\.\\SevenValorante", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    }

    template <typename T>
    T Read(ULONG pid, ULONG_PTR address) {
        T buffer;
        MEMORY_REQUEST req = { pid, address, (ULONG_PTR)&buffer, sizeof(T) };
        DeviceIoControl(hDriver, IOCTL_READ_MEMORY, &req, sizeof(req), &buffer, sizeof(buffer), 0, 0);
        return buffer;
    }

    void Spoof() {
        MEMORY_REQUEST req = { 0 };
        DeviceIoControl(hDriver, IOCTL_SPOOF_HWID, &req, sizeof(req), 0, 0, 0, 0);
    }
};
