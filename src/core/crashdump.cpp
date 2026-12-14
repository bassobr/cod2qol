#include "core/crashdump.h"
#include "core/log.h"
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>

namespace qol::crash {
namespace {
LPTOP_LEVEL_EXCEPTION_FILTER g_prev = nullptr;

LONG WINAPI onCrash(EXCEPTION_POINTERS* ep) {
    char dir[MAX_PATH], path[MAX_PATH];
    snprintf(dir, sizeof(dir), "%s\\crash", log::modDir());
    CreateDirectoryA(dir, nullptr);
    SYSTEMTIME t;
    GetLocalTime(&t);
    snprintf(path, sizeof(path), "%s\\%04d%02d%02d-%02d%02d%02d.dmp", dir, t.wYear, t.wMonth, t.wDay,
             t.wHour, t.wMinute, t.wSecond);

    QOL_LOG("CRASH: code=0x%08lX addr=%p -> %s", ep->ExceptionRecord->ExceptionCode,
            ep->ExceptionRecord->ExceptionAddress, path);

    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), ep, FALSE};
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f,
                          MINIDUMP_TYPE(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithDataSegs),
                          &mei, nullptr, nullptr);
        CloseHandle(f);
    }
    return g_prev ? g_prev(ep) : EXCEPTION_CONTINUE_SEARCH;
}
} // namespace

void install() { g_prev = SetUnhandledExceptionFilter(onCrash); }
} // namespace qol::crash
