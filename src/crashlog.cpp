#include "crashlog.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <windows.h>

namespace {
char g_context[512] = "(none)";
char g_path[MAX_PATH] = "crash.log";

const char* exceptionName(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION: return "ACCESS_VIOLATION";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_INT_DIVIDE_BY_ZERO: return "INT_DIVIDE_BY_ZERO";
        case EXCEPTION_STACK_OVERFLOW: return "STACK_OVERFLOW";
        case EXCEPTION_ILLEGAL_INSTRUCTION: return "ILLEGAL_INSTRUCTION";
        case EXCEPTION_IN_PAGE_ERROR: return "IN_PAGE_ERROR";
        case 0xC0000409: return "STACK_BUFFER_OVERRUN / fast fail";
        default: return "OTHER";
    }
}

void describeAddress(void* addr, char* out, size_t outSize) {
    HMODULE mod = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCSTR>(addr), &mod) && mod) {
        char name[MAX_PATH] = {0};
        GetModuleFileNameA(mod, name, MAX_PATH);
        const char* base = std::strrchr(name, '\\');
        std::snprintf(out, outSize, "%s+0x%llx", base ? base + 1 : name,
                      static_cast<unsigned long long>(reinterpret_cast<char*>(addr) - reinterpret_cast<char*>(mod)));
    } else {
        std::snprintf(out, outSize, "0x%p", addr);
    }
}

LONG WINAPI onException(EXCEPTION_POINTERS* info) {
    static volatile LONG entered = 0;
    if (InterlockedExchange(&entered, 1)) return EXCEPTION_CONTINUE_SEARCH;

    HANDLE f = CreateFileA(g_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        char line[768];
        DWORD written = 0;
        auto put = [&](const char* s) { WriteFile(f, s, static_cast<DWORD>(std::strlen(s)), &written, nullptr); };

        SYSTEMTIME t;
        GetLocalTime(&t);
        std::snprintf(line, sizeof(line), "Shadow Caster Engine crash log\r\n%04d-%02d-%02d %02d:%02d:%02d\r\n\r\n",
                      t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        put(line);

        const EXCEPTION_RECORD* r = info->ExceptionRecord;
        char where[300];
        describeAddress(r->ExceptionAddress, where, sizeof(where));
        std::snprintf(line, sizeof(line), "Exception: 0x%08lX (%s)\r\nAddress:   %s\r\n",
                      static_cast<unsigned long>(r->ExceptionCode), exceptionName(r->ExceptionCode), where);
        put(line);
        if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
            std::snprintf(line, sizeof(line), "Access:    %s address 0x%llx\r\n",
                          r->ExceptionInformation[0] == 0 ? "read" : (r->ExceptionInformation[0] == 1 ? "write" : "execute"),
                          static_cast<unsigned long long>(r->ExceptionInformation[1]));
            put(line);
        }
        std::snprintf(line, sizeof(line), "\r\nGame state: %s\r\n\r\nStack (module+offset):\r\n", g_context);
        put(line);

        void* frames[48];
        const USHORT n = CaptureStackBackTrace(0, 48, frames, nullptr);
        for (USHORT i = 0; i < n; ++i) {
            describeAddress(frames[i], where, sizeof(where));
            std::snprintf(line, sizeof(line), "  #%02u %s\r\n", static_cast<unsigned>(i), where);
            put(line);
        }
        CloseHandle(f);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
}

void installCrashLog() {

    char exe[MAX_PATH] = {0};
    if (GetModuleFileNameA(nullptr, exe, MAX_PATH)) {
        char* slash = std::strrchr(exe, '\\');
        if (slash) {
            *(slash + 1) = '\0';
            std::snprintf(g_path, sizeof(g_path), "%scrash.log", exe);
        }
    }
    SetUnhandledExceptionFilter(onException);
}

void setCrashContext(const char* text) {
    std::strncpy(g_context, text, sizeof(g_context) - 1);
    g_context[sizeof(g_context) - 1] = '\0';
}

#else

void installCrashLog() {}
void setCrashContext(const char*) {}

#endif
