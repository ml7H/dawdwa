#include "memory.h"
#include "log.h"

bool c_memory::attach(const wchar_t* exe) {
HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
if (snap == INVALID_HANDLE_VALUE) { logline("snapshot falhou %lu", GetLastError()); return false; }

PROCESSENTRY32W pe{ sizeof(pe) };
DWORD exact = 0, fuzzy = 0;
for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
wchar_t low[260]{};
wcsncpy_s(low, pe.szExeFile, 259);
_wcslwr_s(low, 260);
if (!wcsstr(low, L"blood") && !wcsstr(low, L"strike")) continue;
logline("candidato: %ls pid=%lu", pe.szExeFile, pe.th32ProcessID);
if (!fuzzy) fuzzy = pe.th32ProcessID;
if (_wcsicmp(pe.szExeFile, exe) == 0) { exact = pe.th32ProcessID; break; }
}
CloseHandle(snap);

pid = exact ? exact : fuzzy;
if (!pid) { logline("nenhum processo candidato"); return false; }
logline("pid escolhido=%lu exato=%d", pid, (int)(exact != 0));

proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
if (!proc) {
logline("OpenProcess completo falhou %lu", GetLastError());
proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
}
if (!proc) { logline("OpenProcess leitura falhou %lu", GetLastError()); return false; }

module_name = exe;
base = module_base(exe);
if (!base) { logline("modulo base nao resolvido"); return false; }
logline("base=0x%p tam=0x%zX", (void*)base, mod_size);
return true;
}

void c_memory::detach() {
if (proc) CloseHandle(proc);
proc = nullptr;
pid = 0;
base = 0;
mod_size = 0;
}

uintptr_t c_memory::module_base(const wchar_t* name) const {
HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
if (snap == INVALID_HANDLE_VALUE) { logline("snapshot de modulos falhou %lu", GetLastError()); return 0; }

MODULEENTRY32W me{ sizeof(me) };
uintptr_t result = 0, first = 0;
size_t rsize = 0, fsize = 0;
for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) {
if (!first) { first = (uintptr_t)me.modBaseAddr; fsize = me.modBaseSize; }
if (name && _wcsicmp(me.szModule, name) == 0) { result = (uintptr_t)me.modBaseAddr; rsize = me.modBaseSize; break; }
}
CloseHandle(snap);
if (result) { mod_size = rsize; return result; }
mod_size = fsize;
return first;
}
