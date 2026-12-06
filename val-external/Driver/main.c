#include "stealth.h"

static PDEVICE_OBJECT g_Device;

static NTSTATUS StCopyRead(PST_READ r)
{
    PEPROCESS p = NULL; SIZE_T c = 0; NTSTATUS st;
    if (r->size == 0 || r->size > STEALTH_MAX_RW) return STATUS_INVALID_BUFFER_SIZE;
    if (!r->address || !r->out || !r->pid) return STATUS_INVALID_PARAMETER;
    st = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &p);
    if (!NT_SUCCESS(st)) return st;
    __try {
        ProbeForWrite((PVOID)(ULONG_PTR)r->out, r->size, 1);
        st = MmCopyVirtualMemory(p, (PVOID)(ULONG_PTR)r->address, PsGetCurrentProcess(),
                                 (PVOID)(ULONG_PTR)r->out, r->size, UserMode, &c);
    } __except (EXCEPTION_EXECUTE_HANDLER) { st = GetExceptionCode(); }
    ObDereferenceObject(p);
    if (NT_SUCCESS(st) && c != r->size) return STATUS_PARTIAL_COPY;
    return st;
}

static NTSTATUS StCopyWrite(PST_WRITE r)
{
    PEPROCESS p = NULL; SIZE_T c = 0; NTSTATUS st;
    if (r->size == 0 || r->size > STEALTH_MAX_RW) return STATUS_INVALID_BUFFER_SIZE;
    if (!r->address || !r->in || !r->pid) return STATUS_INVALID_PARAMETER;
    st = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &p);
    if (!NT_SUCCESS(st)) return st;
    __try {
        ProbeForRead((PVOID)(ULONG_PTR)r->in, r->size, 1);
        st = MmCopyVirtualMemory(PsGetCurrentProcess(), (PVOID)(ULONG_PTR)r->in, p,
                                 (PVOID)(ULONG_PTR)r->address, r->size, UserMode, &c);
    } __except (EXCEPTION_EXECUTE_HANDLER) { st = GetExceptionCode(); }
    ObDereferenceObject(p);
    if (NT_SUCCESS(st) && c != r->size) return STATUS_PARTIAL_COPY;
    return st;
}

static NTSTATUS StBatch(PST_BATCH r)
{
    PEPROCESS p = NULL; NTSTATUS st; ULONG i;
    if (r->count == 0 || r->count > ST_BATCH_MAX) return STATUS_INVALID_PARAMETER;
    st = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &p);
    if (!NT_SUCCESS(st)) return st;
    for (i = 0; i < r->count; i++) {
        PST_ENTRY e = &r->entries[i];
        SIZE_T got = 0;
        e->status = STATUS_SUCCESS;
        if (e->size == 0 || e->size > STEALTH_MAX_RW || !e->address || !e->out) {
            e->status = STATUS_INVALID_PARAMETER; continue;
        }
        __try {
            ProbeForWrite((PVOID)(ULONG_PTR)e->out, e->size, 1);
            e->status = MmCopyVirtualMemory(p, (PVOID)(ULONG_PTR)e->address, PsGetCurrentProcess(),
                                            (PVOID)(ULONG_PTR)e->out, e->size, UserMode, &got);
            if (NT_SUCCESS(e->status) && got != e->size) e->status = STATUS_PARTIAL_COPY;
        } __except (EXCEPTION_EXECUTE_HANDLER) { e->status = GetExceptionCode(); }
    }
    ObDereferenceObject(p);
    return STATUS_SUCCESS;
}

static NTSTATUS StScan(PST_SCAN r)
{
    PEPROCESS p = NULL; PUCHAR buf; NTSTATUS st; ULONG64 cur; ULONG pl;
    if (!r->pid || r->patLen == 0 || r->patLen > 64 || r->start >= r->end) return STATUS_INVALID_PARAMETER;
    pl = r->patLen;
    if (r->maxResults == 0) r->maxResults = 1;
    if (r->maxResults > ST_SCAN_MAXRES) r->maxResults = ST_SCAN_MAXRES;
    st = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)r->pid, &p);
    if (!NT_SUCCESS(st)) return st;
    buf = ExAllocatePool2(POOL_FLAG_NON_PAGED, ST_SCAN_CHUNK + 64, ST_TAG);
    if (!buf) { ObDereferenceObject(p); return STATUS_INSUFFICIENT_RESOURCES; }
    r->found = 0;
    for (cur = r->start; cur < r->end && r->found < r->maxResults; ) {
        SIZE_T want = (SIZE_T)ST_MIN((ULONG64)ST_SCAN_CHUNK, r->end - cur), got = 0;
        ULONG i;
        if (!NT_SUCCESS(MmCopyVirtualMemory(p, (PVOID)(ULONG_PTR)cur, PsGetCurrentProcess(),
                                            buf, want, UserMode, &got)) || got < pl) {
            cur += ST_SCAN_CHUNK; continue;
        }
        for (i = 0; i + pl <= got; i++) {
            ULONG j;
            for (j = 0; j < pl; j++) if (r->mask[j] == 0xFF && buf[i + j] != r->pattern[j]) break;
            if (j == pl) {
                r->results[r->found++] = cur + i;
                if (r->found >= r->maxResults) break;
            }
        }
        if (got <= (SIZE_T)(pl - 1)) break;
        cur += got - (pl - 1);
    }
    ExFreePoolWithTag(buf, ST_TAG);
    ObDereferenceObject(p);
    return r->found ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}

NTSTATUS StCreateClose(PDEVICE_OBJECT d, PIRP I)
{
    UNREFERENCED_PARAMETER(d);
    I->IoStatus.Status = STATUS_SUCCESS; I->IoStatus.Information = 0;
    IoCompleteRequest(I, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

NTSTATUS StDeviceControl(PDEVICE_OBJECT d, PIRP I)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(I);
    PVOID buf = I->AssociatedIrp.SystemBuffer;
    ULONG inL = sp->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outL = sp->Parameters.DeviceIoControl.OutputBufferLength;
    NTSTATUS st = STATUS_INVALID_DEVICE_REQUEST;
    ULONG bytes = 0;
    UNREFERENCED_PARAMETER(d);

    if (I->RequestorMode != UserMode) goto out;

    switch (sp->Parameters.DeviceIoControl.IoControlCode) {
    case IOCTL_ST_PING:
        if (buf && inL >= sizeof(ST_PING) && outL >= sizeof(ST_PING)) {
            PST_PING p = (PST_PING)buf;
            p->magic = ST_MAGIC; p->seed = BUILD_SEED; p->version = 3;
            st = STATUS_SUCCESS; bytes = sizeof(ST_PING);
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    case IOCTL_ST_READ:
        if (buf && inL >= sizeof(ST_READ) && outL >= sizeof(ST_READ)) {
            PST_READ p = (PST_READ)buf;
            st = (p->magic != ST_MAGIC) ? STATUS_REVISION_MISMATCH : StCopyRead(p);
            bytes = sizeof(ST_READ);
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    case IOCTL_ST_WRITE:
        if (buf && inL >= sizeof(ST_WRITE) && outL >= sizeof(ST_WRITE)) {
            PST_WRITE p = (PST_WRITE)buf;
            st = (p->magic != ST_MAGIC) ? STATUS_REVISION_MISMATCH : StCopyWrite(p);
            bytes = sizeof(ST_WRITE);
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    case IOCTL_ST_QUERY_BASE: {
        PEPROCESS p = NULL;
        if (buf && inL >= sizeof(ST_QUERY_BASE) && outL >= sizeof(ST_QUERY_BASE)) {
            PST_QUERY_BASE q = (PST_QUERY_BASE)buf;
            if (q->magic != ST_MAGIC) { st = STATUS_REVISION_MISMATCH; break; }
            if (!NT_SUCCESS(PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)q->pid, &p))) { st = STATUS_NOT_FOUND; break; }
            q->base = (ULONG64)(ULONG_PTR)PsGetProcessSectionBaseAddress(p);
            ObDereferenceObject(p);
            st = q->base ? STATUS_SUCCESS : STATUS_NOT_FOUND;
            bytes = sizeof(ST_QUERY_BASE);
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    }
    case IOCTL_ST_BATCH:
        if (buf && inL >= sizeof(ST_BATCH) && outL >= sizeof(ST_BATCH)) {
            PST_BATCH b = (PST_BATCH)buf;
            if (b->magic != ST_MAGIC) { st = STATUS_REVISION_MISMATCH; break; }
            st = StBatch(b); bytes = inL;
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    case IOCTL_ST_SCAN:
        if (buf && inL >= sizeof(ST_SCAN) && outL >= sizeof(ST_SCAN)) {
            PST_SCAN s = (PST_SCAN)buf;
            if (s->magic != ST_MAGIC) { st = STATUS_REVISION_MISMATCH; break; }
            st = StScan(s); bytes = sizeof(ST_SCAN);
        } else st = STATUS_BUFFER_TOO_SMALL;
        break;
    default: bytes = 0; break;
    }
out:
    I->IoStatus.Status = st; I->IoStatus.Information = bytes;
    IoCompleteRequest(I, IO_NO_INCREMENT);
    return st;
}

VOID DriverUnload(PDRIVER_OBJECT D)
{
    UNREFERENCED_PARAMETER(D);
    if (g_Device) { IoDeleteSymbolicLink(&g_SymLink); IoDeleteDevice(g_Device); g_Device = NULL; }
}

NTSTATUS DriverEntry(PDRIVER_OBJECT D, PUNICODE_STRING R)
{
    NTSTATUS st; ULONG i;
    UNREFERENCED_PARAMETER(R);
    StInitNames();
    st = IoCreateDevice(D, sizeof(DEVICE_EXT), &g_DeviceName, ST_DEVTYPE, FILE_DEVICE_SECURE_OPEN, FALSE, &g_Device);
    if (!NT_SUCCESS(st)) return st;
    st = IoCreateSymbolicLink(&g_SymLink, &g_DeviceName);
    if (!NT_SUCCESS(st)) { IoDeleteDevice(g_Device); g_Device = NULL; return st; }
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) D->MajorFunction[i] = StCreateClose;
    D->MajorFunction[IRP_MJ_DEVICE_CONTROL] = StDeviceControl;
    D->DriverUnload = DriverUnload;
    g_Device->Flags |= DO_BUFFERED_IO;
    g_Device->Flags &= ~DO_DEVICE_INITIALIZING;
    ((PDEVICE_EXT)g_Device->DeviceExtension)->active = 1;
    StHideModule((PVOID)D->DriverStart);
    StHideDriverObject(D);
    return STATUS_SUCCESS;
}

