#pragma once

#include <cstdarg>
#include <cstdio>
#include <mutex>

extern FILE* g_Log;
extern std::mutex g_LogMutex;

inline void DebugLog(const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_LogMutex);
    if (!g_Log) return;

    va_list args;
    va_start(args, fmt);
    std::vfprintf(g_Log, fmt, args);
    va_end(args);
    std::fputc('\n', g_Log);
    std::fflush(g_Log);
}
