#pragma once
#include <ntifs.h>
#include <ntddk.h>

#ifndef BUILD_SEED
#define BUILD_SEED 0x5A17C0DEu
#endif

#define ST_MIX(x)   ((((ULONG)(x) * 2654435761u) >> 13) ^ ((ULONG)(x) * 40503u))
#define ST_DEVTYPE  (0x8000u | (BUILD_SEED & 0x7FFFu))
#define ST_FN(n)    (0x800u | (ST_MIX(BUILD_SEED + (n)) & 0x3FFu))
#define ST_IOCTL(n) CTL_CODE(ST_DEVTYPE, ST_FN(n), METHOD_BUFFERED, FILE_SPECIAL_ACCESS)

#define ST_TAGCH(c) ('A' + ((BUILD_SEED >> ((c) * 5)) & 0x0Fu))
#define ST_TAG      ((ULONG)(ST_TAGCH(0) | (ST_TAGCH(1) << 8) | (ST_TAGCH(2) << 16) | (ST_TAGCH(3) << 24)))
#define ST_MAGIC    (0xC0DE0000u | (BUILD_SEED & 0xFFFFu))

#define IOCTL_ST_PING       ST_IOCTL(1)
#define IOCTL_ST_READ       ST_IOCTL(2)
#define IOCTL_ST_WRITE      ST_IOCTL(3)
#define IOCTL_ST_QUERY_BASE ST_IOCTL(4)
#define IOCTL_ST_BATCH      ST_IOCTL(5)
#define IOCTL_ST_SCAN       ST_IOCTL(6)

#define STEALTH_MAX_RW 0x1000u
#define ST_BATCH_MAX   128
#define ST_SCAN_CHUNK  0x10000u
#define ST_SCAN_MAXRES 32
#define ST_MIN(a, b)   ((a) < (b) ? (a) : (b))

#pragma pack(push, 1)
typedef struct _ST_PING { ULONG magic; ULONG seed; ULONG version; } ST_PING, *PST_PING;
typedef struct _ST_READ { ULONG pid, size, magic, _pad; ULONG64 address, out; } ST_READ, *PST_READ;
typedef struct _ST_WRITE { ULONG pid, size, magic, _pad; ULONG64 address, in; } ST_WRITE, *PST_WRITE;
typedef struct _ST_QUERY_BASE { ULONG pid; ULONG magic; ULONG64 base; } ST_QUERY_BASE, *PST_QUERY_BASE;
typedef struct _ST_ENTRY { ULONG size; ULONG status; ULONG64 address; ULONG64 out; } ST_ENTRY, *PST_ENTRY;
typedef struct _ST_BATCH { ULONG pid, count, magic, _pad; ST_ENTRY entries[1]; } ST_BATCH, *PST_BATCH;
typedef struct _ST_SCAN {
    ULONG pid, magic, maxResults, patLen;
    ULONG64 start, end;
    UCHAR pattern[64];
    UCHAR mask[64];
    ULONG found, _pad;
    ULONG64 results[ST_SCAN_MAXRES];
} ST_SCAN, *PST_SCAN;
#pragma pack(pop)

typedef struct _DEVICE_EXT { ULONG active; } DEVICE_EXT, *PDEVICE_EXT;

extern UNICODE_STRING g_DeviceName;
extern UNICODE_STRING g_SymLink;
extern UNICODE_STRING g_DeviceBase;

NTSTATUS StInitNames(VOID);
VOID     StHideModule(PDRIVER_OBJECT DriverObject);
VOID     StHideDriverObject(PDRIVER_OBJECT DriverObject);

NTKERNELAPI NTSTATUS MmCopyVirtualMemory(PEPROCESS, PVOID, PEPROCESS, PVOID, SIZE_T, KPROCESSOR_MODE, PSIZE_T);
NTKERNELAPI PVOID PsGetProcessSectionBaseAddress(PEPROCESS);

DRIVER_INITIALIZE DriverEntry;
DRIVER_UNLOAD DriverUnload;
_Dispatch_type_(IRP_MJ_CREATE) DRIVER_DISPATCH StCreateClose;
_Dispatch_type_(IRP_MJ_DEVICE_CONTROL) DRIVER_DISPATCH StDeviceControl;


typedef struct _KLDR_DATA_TABLE_ENTRY {
    LIST_ENTRY InLoadOrderLinks;
    LIST_ENTRY InMemoryOrderLinks;
    LIST_ENTRY InInitializationOrderLinks;
    PVOID  DllBase;
    PVOID  EntryPoint;
    ULONG  SizeOfImage;
    UNICODE_STRING FullDllName;
    UNICODE_STRING BaseDllName;
} KLDR_DATA_TABLE_ENTRY, *PKLDR_DATA_TABLE_ENTRY;

#ifndef OBJECT_TO_OBJECT_HEADER
#define OBJECT_TO_OBJECT_HEADER(o) CONTAINING_RECORD((o), OBJECT_HEADER, Body)
#endif
#define ST_NAMEINFO(o) ((POBJECT_HEADER_NAME_INFO)((PUCHAR)OBJECT_TO_OBJECT_HEADER(o) - sizeof(OBJECT_HEADER_NAME_INFO)))