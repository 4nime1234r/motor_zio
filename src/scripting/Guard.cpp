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
#else
#include <csetjmp>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <dlfcn.h>
#include <execinfo.h>

#include "internal/Process.h"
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
constexpr int kSignals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL};
constexpr int kDepth     = 64;

struct Trap
{
    sigjmp_buf jump;
    volatile sig_atomic_t armed = 0;
    int signal                  = 0;
    void* frames[kDepth]{};
    int count = 0;
};

thread_local Trap trap;
struct sigaction previous[NSIG];

bool fromScripts(void* const* frames, int count)
{
    for (int i = 0; i < count; ++i)
    {
        Dl_info info{};
        if (dladdr(frames[i], &info) && info.dli_fname && std::strstr(info.dli_fname, "/loaded/Scripts_"))
            return true;
    }
    return false;
}

void onSignal(int number, siginfo_t* info, void* context)
{
    if (trap.armed)
    {
        trap.count = backtrace(trap.frames, kDepth);
        if (fromScripts(trap.frames, trap.count))
        {
            trap.armed  = 0;
            trap.signal = number;
            siglongjmp(trap.jump, 1);
        }
    }
    const struct sigaction& old = previous[number];
    if (old.sa_flags & SA_SIGINFO)
        old.sa_sigaction(number, info, context);
    else if (old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN)
        old.sa_handler(number);
    else
        std::signal(number, SIG_DFL);
}

void installHandlers()
{
    static const bool installed = [] {
        void* warm[1];
        backtrace(warm, 1);
        for (const int number : kSignals)
        {
            struct sigaction action{};
            action.sa_sigaction = onSignal;
            action.sa_flags     = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
            sigemptyset(&action.sa_mask);
            sigaction(number, &action, &previous[number]);
        }
        return true;
    }();
    static thread_local char stack[65536];
    static thread_local const bool stacked = [] {
        stack_t current{};
        sigaltstack(nullptr, &current);
        if (current.ss_flags & SS_DISABLE)
        {
            stack_t alternate{};
            alternate.ss_sp   = stack;
            alternate.ss_size = sizeof(stack);
            sigaltstack(&alternate, nullptr);
        }
        return true;
    }();
    (void)installed;
    (void)stacked;
}

void locate(Failure& failure)
{
    for (int i = 0; i < trap.count; ++i)
    {
        Dl_info info{};
        if (!dladdr(trap.frames[i], &info) || !info.dli_fname || !std::strstr(info.dli_fname, "/loaded/Scripts_"))
            continue;
        char offset[32];
        std::snprintf(offset, sizeof(offset), "0x%llx",
                      static_cast<unsigned long long>(static_cast<char*>(trap.frames[i]) -
                                                      static_cast<char*>(info.dli_fbase) - 1));
        std::string where;
        zio::process::run({"addr2line", "-e", info.dli_fname, offset}, {}, [&](const std::string& line) { where = line; });
        const std::size_t colon = where.rfind(':');
        if (colon == std::string::npos || where.find("/assets/scripts/") == std::string::npos)
            continue;
        failure.file = where.substr(0, colon);
        failure.line = std::strtoul(where.c_str() + colon + 1, nullptr, 10);
        break;
    }
}

void observed(Script& script, ScriptPhase phase, float dt, Failure*) { call(script, phase, dt); }

}

void recordThrow()
{
    if (!trap.armed)
        return;
    void* frames[kDepth];
    const int count = backtrace(frames, kDepth);
    if (!fromScripts(frames, count))
        return;
    std::memcpy(trap.frames, frames, sizeof(void*) * static_cast<std::size_t>(count));
    trap.count = count;
}

namespace
{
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
    installHandlers();
    const Trap outer = trap;
    bool ok          = false;
    if (sigsetjmp(trap.jump, 1) == 0)
    {
        trap.armed = 1;
        trap.count = 0;
        ok         = caught(script, phase, dt, failure);
        if (!ok && failure->file.empty())
            locate(*failure);
    }
    else
    {
        failure->code = static_cast<unsigned long>(trap.signal);
        locate(*failure);
    }
    trap = outer;
    return ok;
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
    if (failure.code == SIGSEGV || failure.code == SIGBUS)
        return "acceso a memoria no valida (puntero vacio o ya borrado)";
    if (failure.code == SIGFPE)
        return "division entre cero";
    return "fallo " + std::to_string(failure.code);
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

#if !defined(_WIN32)
extern "C" void __cxa_throw(void* object, void* type, void (*destroy)(void*))
{
    using Throw            = void (*)(void*, void*, void (*)(void*));
    static const Throw next = reinterpret_cast<Throw>(dlsym(RTLD_NEXT, "__cxa_throw"));
    zio::scripting::recordThrow();
    next(object, type, destroy);
    __builtin_unreachable();
}
#endif
