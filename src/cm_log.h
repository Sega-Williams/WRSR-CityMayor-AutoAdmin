#pragma once
// cm_log.h - the plugin's own log file plus the host log, used by every layer.
#include "tesmio_plugin.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

namespace cm {

static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_logLock;
static bool g_logLockInit = false;

static void CmLogInit()
{
    if (!g_logLockInit) { InitializeCriticalSection(&g_logLock); g_logLockInit = true; }
    if (g_log == INVALID_HANDLE_VALUE) g_log = TsmOpenLog("city_mayor.log");
}

static void CmLogShutdown()
{
    if (g_log != INVALID_HANDLE_VALUE) { CloseHandle(g_log); g_log = INVALID_HANDLE_VALUE; }
    if (g_logLockInit) { DeleteCriticalSection(&g_logLock); g_logLockInit = false; }
}

static void CmLog(const char* fmt, ...)
{
    char line[1200];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0) { line[0]=0; n=0; }
    if (n >= (int)sizeof(line)) line[sizeof(line)-1] = 0;

    SYSTEMTIME st; GetLocalTime(&st);
    char full[1400];
    int m = _snprintf(full, sizeof(full),
        "[%02u:%02u:%02u.%03u] %s\r\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, line);
    if (m < 0) return;
    if (m >= (int)sizeof(full)) m = (int)sizeof(full)-1;

    if (g_logLockInit) EnterCriticalSection(&g_logLock);
    TsmWrite(g_log, full, m);
    if (g_logLockInit) LeaveCriticalSection(&g_logLock);
    if (H && H->log) H->log("[city_mayor] %s", line);
}

} // namespace cm
