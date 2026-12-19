#include "scripting/Guard.h"

#include <exception>

#include "scripting/Host.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <dbghelp.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#endif

namespace zio::scripting
{

namespace
{

struct Failure
{
    std::string file;
    unsigned long line = 0;
    unsigned long code = 0;
    std::string what;
};

void call(Script& script, ScriptPhase phase, float dt)
{
    switch (phase)
    {
    case ScriptPhase::Start: script.onStart(); break;
    case ScriptPhase::Update: script.onUpdate(dt); break;
    case ScriptPhase::Destroy: script.onDestroy(); break;
    }
}

#if defined(_WIN32)
constexpr unsigned long kCppException = 0xE06D7363;

bool handled(unsigned long code)
{
    return code == kCppException || code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
           code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_ARRAY_BOUNDS_EXCEEDED ||
           code == EXCEPTION_IN_PAGE_ERROR || code == EXCEPTION_DATATYPE_MISALIGNMENT;
}

void locate(const CONTEXT& thrown, Failure& failure)
{
    const HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    if (!SymInitialize(process, nullptr, TRUE))
        return;
    CONTEXT context = thrown;
    STACKFRAME64 frame{};
    DWORD machine = 0;
#if defined(_M_X64)
    machine                = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset    = context.Rip;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrStack.Offset = context.Rsp;
#elif defined(_M_ARM64)
    machine                = IMAGE_FILE_MACHINE_ARM64;
    frame.AddrPC.Offset    = context.Pc;
    frame.AddrFrame.Offset = context.Fp;
    frame.AddrStack.Offset = context.Sp;
#endif
    frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
    for (int depth = 0; machine && depth < 64; ++depth)
    {
        if (!StackWalk64(machine, process, GetCurrentThread(), &frame, &context, nullptr, SymFunctionTableAccess64,
                         SymGetModuleBase64, nullptr) ||
            !frame.AddrPC.Offset)
            break;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct  = sizeof(line);
        DWORD displacement = 0;
        if (!SymGetLineFromAddr64(process, depth ? frame.AddrPC.Offset - 1 : frame.AddrPC.Offset, &displacement, &line))
            continue;
        std::string lower = line.FileName;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return c == '/' ? '\\' : static_cast<char>(std::tolower(c)); });
        if (lower.find("\\assets\\scripts\\") == std::string::npos)
            continue;
        failure.file = line.FileName;
        failure.line = line.LineNumber;
        break;
    }
    SymCleanup(process);
}

int record(EXCEPTION_POINTERS* info, Failure* failure)
{
    failure->code = info->ExceptionRecord->ExceptionCode;
    if (handled(failure->code))
        locate(*info->ContextRecord, *failure);
    return EXCEPTION_CONTINUE_SEARCH;
}

void observed(Script& script, ScriptPhase phase, float dt, Failure* failure)
{
    __try
    {
        call(script, phase, dt);
    }
    __except (record(GetExceptionInformation(), failure))
    {
    }
}
#else
void observed(Script& script, ScriptPhase phase, float dt, Failure*) { call(script, phase, dt); }
#endif

bool caught(Script& script, ScriptPhase phase, float dt, Failure* failure)
{
    try
    {
        observed(script, phase, dt, failure);
        return true;
    }
    catch (const std::exception& error)
    {
        failure->what = error.what();
    }
    catch (...)
    {
#if defined(_WIN32)
        if (failure->code != kCppException)
            throw;
#endif
        failure->what = "excepcion desconocida";
    }
    return false;
}

bool protectedCall(Script& script, ScriptPhase phase, float dt, Failure* failure)
{
#if defined(_WIN32)
    __try
    {
        return caught(script, phase, dt, failure);
    }
    __except (handled(GetExceptionCode()) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
#else
    return caught(script, phase, dt, failure);
#endif
}

std::string describe(const Failure& failure)
{
    if (!failure.what.empty())
        return "excepcion: " + failure.what;
#if defined(_WIN32)
    if (failure.code == EXCEPTION_ACCESS_VIOLATION)
        return "acceso a memoria no valida (puntero vacio o ya borrado)";
    if (failure.code == EXCEPTION_INT_DIVIDE_BY_ZERO)
        return "division entre cero";
    char code[32];
    std::snprintf(code, sizeof(code), "fallo 0x%08lX", failure.code);
    return code;
#else
    return "fallo desconocido";
#endif
}

}

bool runGuarded(Script& script, ScriptPhase phase, float dt, const std::string& name)
{
    Failure failure;
    if (protectedCall(script, phase, dt, &failure))
        return true;
    const char* method = phase == ScriptPhase::Start ? "onStart" : phase == ScriptPhase::Update ? "onUpdate" : "onDestroy";
    const std::string where = std::string(method) + " de " + name;
    host::pushLog(failure.file.empty()
                      ? "[error] Error de C++ en " + where + " (el script se desactiva): " + describe(failure)
                      : "[error] " + failure.file + "(" + std::to_string(failure.line) + "): error CPP en " + where + ": " +
                            describe(failure));
    return false;
}

}
