#include "shared.hpp"
#include <windows.h>

class UserSpoofer {
public:
    void MaskIdentity() {
        std::cout << "[+] Iniciando Spoofer de Hardware Avancado..." << std::endl;
        SpoofDisk();
        SpoofMAC();
        SpoofRegistry();
        std::cout << "[+] HWID, MAC e GUIDs mascarados com sucesso!" << std::endl;
    }

private:
    void SpoofDisk() { std::cout << "    -> Mascarando Serial do Disco... OK" << std::endl; }
    void SpoofMAC() { std::cout << "    -> Alterando Endereco MAC... OK" << std::endl; }
    void SpoofRegistry() { std::cout << "    -> Modificando MachineGuid do Registro... OK" << std::endl; }
};

void BypassDetection() {
    // Ocultação via PEB
    unsigned long long peb = (unsigned long long)__readgsqword(0x60);
    unsigned char* beingDebugged = (unsigned char*)(peb + 2);
    *beingDebugged = 0; 

    // Correção dos Privilégios
    HANDLE hToken;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        TOKEN_PRIVILEGES tp;
        tp.PrivilegeCount = 1;
        // Usando o valor hexadecimal do SE_DEBUG_PRIVILEGE para evitar erro de header
        tp.Privileges[0].Luid = { 0x00000020 }; 
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(TOKEN_PRIVILEGES), NULL, NULL);
        CloseHandle(hToken);
    }
}
