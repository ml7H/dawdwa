#pragma once


#define IOCTL_READ_MEMORY  0x800
#define IOCTL_WRITE_MEMORY 0x801
#define IOCTL_SPOOF_HWID    0x802

typedef struct _MEMORY_REQUEST {
    ULONG ProcessId;
    ULONG_PTR Address;
    ULONG_PTR Buffer;
    SIZE_T Size;
} MEMORY_REQUEST, *PMEMORY_REQUEST;

