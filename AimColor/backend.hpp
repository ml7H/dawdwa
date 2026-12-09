#pragma once

// 0 = SendInput (fallback), 1 = Interception (driver)
void        InputBackendInit();
void        InputBackendShutdown();
bool        InputBackendSendMove(int dx, int dy);
bool        InputBackendApply(int mode);
int         InputBackendActive();
const char* InputBackendName();