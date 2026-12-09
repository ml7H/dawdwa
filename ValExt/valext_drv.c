#include <ntifs.h>

#define IOCTL_BASE CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_READ CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)

typedef struct { ULONG pid; ULONG pad; ULONGLONG addr; ULONGLONG size; ULONGLONG base; } REQ;

static NTSTATUS Pass(PDEVICE_OBJECT d, PIRP irp) {
    UNREFERENCED_PARAMETER(d);
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS Dispatch(PDEVICE_OBJECT d, PIRP irp) {
    UNREFERENCED_PARAMETER(d);
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    REQ* r = (REQ*)irp->AssociatedIrp.SystemBuffer;
    const ULONG outLen = s->Parameters.DeviceIoControl.OutputBufferLength;
    const ULONG code = s->Parameters.DeviceIoControl.IoControlCode;
    NTSTATUS st = STATUS_INVALID_PARAMETER;
    PEPROCESS ep = NULL;

    if (!r) {
        st = STATUS_INVALID_PARAMETER;
    } else if (code == IOCTL_BASE) {
        if (NT_SUCCESS(PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &ep))) {
            KAPC_STATE apc;
            KeStackAttachProcess(ep, &apc);
            r->base = (ULONGLONG)PsGetProcessSectionBaseAddress(ep);
            KeUnstackDetachProcess(&apc);
            ObDereferenceObject(ep);
            st = r->base ? STATUS_SUCCESS : STATUS_NOT_FOUND;
        } else {
            st = STATUS_NOT_FOUND;
        }
    } else if (code == IOCTL_READ) {
        if (r->size && r->size <= 0x100000 && outLen >= sizeof(REQ) + r->size) {
            if (NT_SUCCESS(PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &ep))) {
                SIZE_T got = 0;
                st = MmCopyVirtualMemory(ep, (PVOID)(ULONG_PTR)r->addr, PsGetCurrentProcess(),
                                         (PVOID)(r + 1), (SIZE_T)r->size, KernelMode, &got);
                ObDereferenceObject(ep);
                if (NT_SUCCESS(st)) r->size = got;
            } else {
                st = STATUS_NOT_FOUND;
            }
        } else {
            st = STATUS_BUFFER_TOO_SMALL;
        }
    }

    irp->IoStatus.Status = st;
    irp->IoStatus.Information = NT_SUCCESS(st) ? sizeof(REQ) : 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING reg) {
    UNREFERENCED_PARAMETER(reg);
    UNICODE_STRING dev, sym;
    PDEVICE_OBJECT devObj = NULL;
    RtlInitUnicodeString(&dev, L"\\Device\\ValExt");
    RtlInitUnicodeString(&sym, L"\\??\\ValExt");

    NTSTATUS st = IoCreateDevice(drv, 0, &dev, FILE_DEVICE_UNKNOWN, 0, FALSE, &devObj);
    if (!NT_SUCCESS(st)) return st;

    st = IoCreateSymbolicLink(&sym, &dev);
    if (!NT_SUCCESS(st)) { IoDeleteDevice(devObj); return st; }

    drv->MajorFunction[IRP_MJ_CREATE] = Pass;
    drv->MajorFunction[IRP_MJ_CLEANUP] = Pass;
    drv->MajorFunction[IRP_MJ_CLOSE] = Pass;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = Dispatch;
    return STATUS_SUCCESS;
}
