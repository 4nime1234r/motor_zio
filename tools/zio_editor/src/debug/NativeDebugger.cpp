#if defined(_WIN32)

#include "debug/Debugger.h"
#include "debug/GameOutput.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <dbghelp.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <optional>
#include <thread>

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

constexpr DWORD kRegisterRbp = 334;
constexpr DWORD kRegisterRsp = 335;
constexpr int kMaxSteps      = 200000;

std::string narrow(const std::wstring& text)
{
    if (text.empty())
        return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(size), 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring quote(const fs::path& path) { return L"\"" + path.wstring() + L"\""; }

struct Line
{
    fs::path file;
    std::size_t number = 0;
    DWORD displacement = 0;
};

class NativeDebugger final : public Debugger
{
public:
    ~NativeDebugger() override { stop(); }

    bool start(const DebugLaunch& launch, std::string* error) override
    {
        stop();
        launch_  = launch;
        wanted_  = launch.breakpoints;
        quit_    = false;
        started_ = 0;
        thread_  = std::thread([this]() { run(); });
        while (started_ == 0)
            Sleep(5);
        if (started_ > 0)
            return true;
        thread_.join();
        if (error)
            *error = "No se pudo iniciar el juego para depurarlo.";
        return false;
    }

    void command(DebugCommand command) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        commands_.push_back(command);
    }

    void setBreakpoints(std::vector<Breakpoint> breakpoints) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        wanted_  = std::move(breakpoints);
        changed_ = true;
    }

    void stop() override
    {
        quit_ = true;
        if (thread_.joinable())
            thread_.join();
    }

private:
    void run()
    {
        std::wstring command = quote(launch_.executable) + L" --depurar " + quote(launch_.projectRoot) + L" " +
                               quote(launch_.scene) + L" cpp";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION info{};
        if (!output_.open(startup) ||
            !CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, DEBUG_ONLY_THIS_PROCESS | CREATE_NO_WINDOW, nullptr,
                            launch_.projectRoot.c_str(), &startup, &info))
        {
            started_ = -1;
            return;
        }
        output_.launched();
        process_ = info.hProcess;
        mainId_  = info.dwThreadId;
        CloseHandle(info.hThread);
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
        SymInitialize(process_, nullptr, FALSE);
        started_ = 1;

        bool exited = false;
        while (!exited)
        {
            if (quit_)
                TerminateProcess(process_, 0);
            applyBreakpointChanges();
            forwardOutput();
            DEBUG_EVENT event{};
            if (!WaitForDebugEvent(&event, 30))
                continue;
            DWORD status = DBG_CONTINUE;
            switch (event.dwDebugEventCode)
            {
            case CREATE_PROCESS_DEBUG_EVENT:
                threads_[event.dwThreadId] = event.u.CreateProcessInfo.hThread;
                loadModule(event.u.CreateProcessInfo.hFile, event.u.CreateProcessInfo.lpBaseOfImage);
                break;
            case CREATE_THREAD_DEBUG_EVENT:
                threads_[event.dwThreadId] = event.u.CreateThread.hThread;
                break;
            case EXIT_THREAD_DEBUG_EVENT:
                threads_.erase(event.dwThreadId);
                break;
            case LOAD_DLL_DEBUG_EVENT:
                loadModule(event.u.LoadDll.hFile, event.u.LoadDll.lpBaseOfDll);
                break;
            case EXCEPTION_DEBUG_EVENT:
                status = exception(event);
                break;
            case EXIT_PROCESS_DEBUG_EVENT:
                exited = true;
                break;
            default:
                break;
            }
            ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status);
        }

        forwardOutput();
        output_.close();
        SymCleanup(process_);
        CloseHandle(process_);
        process_ = nullptr;
        threads_.clear();
        active_.clear();
        temporary_.clear();
        scripts_  = 0;
        rearm_    = 0;
        stepping_ = false;
        emit({DebugEvent::Kind::Exited, "Depuración terminada.", {}, {}});
    }

    void forwardOutput()
    {
        for (std::string& line : output_.lines())
            emit({DebugEvent::Kind::Output, std::move(line), {}, {}});
    }

    void loadModule(HANDLE file, void* base)
    {
        if (!file)
            return;
        wchar_t path[1024];
        const DWORD length = GetFinalPathNameByHandleW(file, path, 1024, FILE_NAME_NORMALIZED);
        if (length > 0 && length < 1024)
        {
            std::wstring name(path);
            if (name.starts_with(L"\\\\?\\"))
                name.erase(0, 4);
            const bool isScripts = fs::path(name).filename().wstring().starts_with(L"Scripts_");
            const DWORD64 loaded = SymLoadModuleExW(process_, file, name.c_str(), nullptr, reinterpret_cast<DWORD64>(base),
                                                    0, nullptr, 0);
            if (isScripts && loaded)
            {
                scripts_ = loaded;
                insertAll();
            }
        }
        CloseHandle(file);
    }

    bool patch(DWORD64 address, std::uint8_t byte, std::uint8_t* previous)
    {
        void* target = reinterpret_cast<void*>(address);
        SIZE_T done  = 0;
        if (previous && !ReadProcessMemory(process_, target, previous, 1, &done))
            return false;
        DWORD protection = 0;
        VirtualProtectEx(process_, target, 1, PAGE_EXECUTE_READWRITE, &protection);
        const bool ok = WriteProcessMemory(process_, target, &byte, 1, &done) != 0;
        VirtualProtectEx(process_, target, 1, protection, &protection);
        FlushInstructionCache(process_, target, 1);
        return ok;
    }

    void insertAll()
    {
        std::vector<Breakpoint> wanted;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            wanted   = wanted_;
            changed_ = false;
        }
        for (const Breakpoint& breakpoint : wanted)
        {
            IMAGEHLP_LINEW64 line{};
            line.SizeOfStruct = sizeof(line);
            LONG displacement = 0;
            const std::wstring file = fs::path(breakpoint.file).make_preferred().wstring();
            if (!SymGetLineFromNameW64(process_, nullptr, file.c_str(), static_cast<DWORD>(breakpoint.line), &displacement, &line))
                continue;
            std::uint8_t original = 0;
            if (!active_.count(line.Address) && patch(line.Address, 0xCC, &original))
                active_[line.Address] = original;
        }
    }

    void applyBreakpointChanges()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!changed_ || !scripts_)
                return;
        }
        for (const auto& [address, original] : active_)
            patch(address, original, nullptr);
        active_.clear();
        insertAll();
    }

    std::optional<Line> lineAt(DWORD64 address)
    {
        if (!scripts_ || SymGetModuleBase64(process_, address) != scripts_)
            return std::nullopt;
        IMAGEHLP_LINEW64 line{};
        line.SizeOfStruct  = sizeof(line);
        DWORD displacement = 0;
        if (!SymGetLineFromAddrW64(process_, address, &displacement, &line) || line.LineNumber >= 0xF00000)
            return std::nullopt;
        return Line{line.FileName, line.LineNumber, displacement};
    }

    static CONTEXT contextOf(HANDLE thread)
    {
        CONTEXT context{};
        context.ContextFlags = CONTEXT_FULL;
        GetThreadContext(thread, &context);
        return context;
    }

    DWORD64 readPointer(DWORD64 address)
    {
        DWORD64 value = 0;
        SIZE_T done   = 0;
        ReadProcessMemory(process_, reinterpret_cast<void*>(address), &value, sizeof(value), &done);
        return value;
    }

    static void singleStep(HANDLE thread)
    {
        CONTEXT context = contextOf(thread);
        context.EFlags |= 0x100;
        SetThreadContext(thread, &context);
    }

    DWORD exception(const DEBUG_EVENT& event)
    {
        const EXCEPTION_RECORD& record = event.u.Exception.ExceptionRecord;
        const DWORD64 address          = reinterpret_cast<DWORD64>(record.ExceptionAddress);
        const auto found               = threads_.find(event.dwThreadId);
        if (found == threads_.end())
            return DBG_EXCEPTION_NOT_HANDLED;
        const HANDLE thread = found->second;

        if (record.ExceptionCode == EXCEPTION_BREAKPOINT)
        {
            const bool user      = active_.count(address) > 0;
            const bool temporary = temporary_.count(address) > 0;
            if (!user && !temporary)
                return DBG_CONTINUE;
            const std::uint8_t original = user ? active_[address] : temporary_[address];
            patch(address, original, nullptr);
            CONTEXT context = contextOf(thread);
            context.Rip     = address;
            SetThreadContext(thread, &context);
            temporary_.erase(address);
            if (user)
                rearm_ = address;

            if (user)
            {
                clearTemporary();
                stepping_ = false;
                pause(thread);
            }
            else if (stepping_ && event.dwThreadId == mainId_)
            {
                if (reached(context))
                {
                    stepping_ = false;
                    pause(thread);
                }
                else
                    stepOnce(thread);
            }
            return DBG_CONTINUE;
        }

        if (record.ExceptionCode == EXCEPTION_SINGLE_STEP)
        {
            if (rearm_)
            {
                if (active_.count(rearm_))
                    patch(rearm_, 0xCC, nullptr);
                rearm_ = 0;
            }
            if (stepping_ && event.dwThreadId == mainId_)
                trace(thread);
            return DBG_CONTINUE;
        }

        if (!event.u.Exception.dwFirstChance)
        {
            char text[96];
            std::snprintf(text, sizeof(text), "El juego falló con la excepción 0x%08lX.", record.ExceptionCode);
            emit({DebugEvent::Kind::Output, text, {}, {}});
            stepping_ = false;
            pause(thread);
        }
        return DBG_EXCEPTION_NOT_HANDLED;
    }

    void clearTemporary()
    {
        for (const auto& [address, original] : temporary_)
            patch(address, original, nullptr);
        temporary_.clear();
    }

    bool reached(const CONTEXT& context)
    {
        const auto line = lineAt(context.Rip);
        if (!line)
            return false;
        if (mode_ == DebugCommand::StepOut)
            return context.Rsp > startRsp_;
        if (context.Rsp > startRsp_)
            return line->displacement == 0 || context.Rsp > startRsp_ + 8;
        if (mode_ == DebugCommand::StepOver && context.Rsp + 8 < startRsp_)
            return false;
        return line->displacement == 0 && (line->number != startLine_ || line->file != startFile_);
    }

    void stepOnce(HANDLE thread)
    {
        const CONTEXT context = contextOf(thread);
        previousRip_          = context.Rip;
        previousRsp_          = context.Rsp;
        if (const auto it = active_.find(context.Rip); it != active_.end())
        {
            patch(context.Rip, it->second, nullptr);
            rearm_ = context.Rip;
        }
        singleStep(thread);
    }

    void runTo(DWORD64 address)
    {
        std::uint8_t original = 0;
        if (!active_.count(address) && !temporary_.count(address) && patch(address, 0xCC, &original))
            temporary_[address] = original;
    }

    void trace(HANDLE thread)
    {
        const CONTEXT context = contextOf(thread);
        if (++steps_ > kMaxSteps)
        {
            stepping_ = false;
            return;
        }
        const DWORD64 pushed = context.Rsp + 8 == previousRsp_ ? readPointer(context.Rsp) : 0;
        const bool called    = pushed > previousRip_ && pushed <= previousRip_ + 15 &&
                            (context.Rip <= previousRip_ || context.Rip > previousRip_ + 15);
        if (called && (mode_ != DebugCommand::StepInto || !lineAt(context.Rip)))
        {
            runTo(pushed);
            return;
        }
        if (!called && context.Rsp > startRsp_ && !lineAt(context.Rip))
        {
            stepping_ = false;
            return;
        }
        if (reached(context))
        {
            stepping_ = false;
            pause(thread);
            return;
        }
        stepOnce(thread);
    }

    std::vector<std::pair<DebugFrame, STACKFRAME64>> walk(HANDLE thread)
    {
        CONTEXT context = contextOf(thread);
        STACKFRAME64 frame{};
        frame.AddrPC.Offset    = context.Rip;
        frame.AddrPC.Mode      = AddrModeFlat;
        frame.AddrFrame.Offset = context.Rbp;
        frame.AddrFrame.Mode   = AddrModeFlat;
        frame.AddrStack.Offset = context.Rsp;
        frame.AddrStack.Mode   = AddrModeFlat;
        std::vector<std::pair<DebugFrame, STACKFRAME64>> frames;
        for (int i = 0; i < 64 && frames.size() < 32; ++i)
        {
            if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process_, thread, &frame, &context, nullptr, SymFunctionTableAccess64,
                             SymGetModuleBase64, nullptr))
                break;
            const DWORD64 pc = frame.AddrPC.Offset;
            const auto line  = lineAt(frames.empty() ? pc : pc - 1);
            if (!line)
            {
                if (!frames.empty())
                    break;
                continue;
            }
            char storage[sizeof(SYMBOL_INFO) + 512]{};
            auto* symbol         = reinterpret_cast<SYMBOL_INFO*>(storage);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen   = 511;
            DWORD64 displacement = 0;
            DebugFrame info;
            info.function = SymFromAddr(process_, pc, &displacement, symbol) ? symbol->Name : "?";
            info.file     = line->file;
            info.line     = line->number;
            frames.push_back({info, frame});
        }
        return frames;
    }

    std::string symbolName(DWORD64 module, ULONG type)
    {
        wchar_t* name = nullptr;
        if (!SymGetTypeInfo(process_, module, type, TI_GET_SYMNAME, &name) || !name)
            return {};
        std::string out = narrow(name);
        LocalFree(name);
        return out;
    }

    std::string formatBase(DWORD64 module, ULONG type, DWORD64 address)
    {
        DWORD basic    = 0;
        ULONG64 length = 0;
        SymGetTypeInfo(process_, module, type, TI_GET_BASETYPE, &basic);
        SymGetTypeInfo(process_, module, type, TI_GET_LENGTH, &length);
        std::uint8_t bytes[8]{};
        SIZE_T done = 0;
        if (length == 0 || length > 8 || !ReadProcessMemory(process_, reinterpret_cast<void*>(address), bytes, length, &done))
            return "?";
        char text[64];
        if (basic == 8)
        {
            float single = 0.f;
            double wide  = 0.0;
            std::memcpy(&single, bytes, 4);
            std::memcpy(&wide, bytes, 8);
            std::snprintf(text, sizeof(text), "%g", length == 4 ? static_cast<double>(single) : wide);
            return text;
        }
        std::uint64_t raw = 0;
        std::memcpy(&raw, bytes, length);
        if (basic == 10)
            return raw ? "true" : "false";
        if (basic == 6 || basic == 13)
        {
            const int shift = static_cast<int>(64 - length * 8);
            return std::to_string(static_cast<long long>(raw << shift) >> shift);
        }
        return std::to_string(raw);
    }

    void describe(std::vector<DebugVariable>& out, const std::string& name, DWORD64 module, ULONG type, DWORD64 address,
                  int depth)
    {
        if (out.size() >= 200)
            return;
        DWORD tag = 0;
        SymGetTypeInfo(process_, module, type, TI_GET_SYMTAG, &tag);
        if (tag == 16)
        {
            out.push_back({name, formatBase(module, type, address), depth});
        }
        else if (tag == 14)
        {
            const DWORD64 target = readPointer(address);
            char text[32];
            std::snprintf(text, sizeof(text), "0x%llX", static_cast<unsigned long long>(target));
            out.push_back({name, text, depth});
            DWORD pointee = 0;
            DWORD kind    = 0;
            if (target && depth < 1 && SymGetTypeInfo(process_, module, type, TI_GET_TYPEID, &pointee) &&
                SymGetTypeInfo(process_, module, pointee, TI_GET_SYMTAG, &kind) && kind == 11)
                members(out, module, pointee, target, depth + 1);
        }
        else if (tag == 11)
        {
            out.push_back({name, "{" + symbolName(module, type) + "}", depth});
            if (depth < 2)
                members(out, module, type, address, depth + 1);
        }
        else if (tag == 12)
        {
            DWORD value = 0;
            SIZE_T done = 0;
            ReadProcessMemory(process_, reinterpret_cast<void*>(address), &value, sizeof(value), &done);
            out.push_back({name, std::to_string(value), depth});
        }
        else
            out.push_back({name, "...", depth});
    }

    void members(std::vector<DebugVariable>& out, DWORD64 module, ULONG type, DWORD64 address, int depth)
    {
        DWORD count = 0;
        if (!SymGetTypeInfo(process_, module, type, TI_GET_CHILDRENCOUNT, &count) || count == 0 || count > 256)
            return;
        std::vector<ULONG> storage(count + 2, 0);
        auto* children  = reinterpret_cast<TI_FINDCHILDREN_PARAMS*>(storage.data());
        children->Count = count;
        if (!SymGetTypeInfo(process_, module, type, TI_FINDCHILDREN, children))
            return;
        for (DWORD i = 0; i < count; ++i)
        {
            const ULONG child = children->ChildId[i];
            DWORD tag         = 0;
            DWORD offset      = 0;
            DWORD childType   = 0;
            SymGetTypeInfo(process_, module, child, TI_GET_SYMTAG, &tag);
            if (tag != 7 || !SymGetTypeInfo(process_, module, child, TI_GET_OFFSET, &offset) ||
                !SymGetTypeInfo(process_, module, child, TI_GET_TYPEID, &childType))
                continue;
            describe(out, symbolName(module, child), module, childType, address + offset, depth);
        }
    }

    struct Locals
    {
        NativeDebugger* self            = nullptr;
        std::vector<DebugVariable>* out = nullptr;
        DWORD64 rsp                     = 0;
        DWORD64 rbp                     = 0;
    };

    static BOOL CALLBACK local(PSYMBOL_INFO symbol, ULONG, PVOID data)
    {
        auto* locals = static_cast<Locals*>(data);
        DWORD64 base = 0;
        if (symbol->Flags & SYMFLAG_REGREL)
            base = symbol->Register == kRegisterRsp ? locals->rsp : symbol->Register == kRegisterRbp ? locals->rbp : 0;
        if (base)
            locals->self->describe(*locals->out, symbol->Name, symbol->ModBase, symbol->TypeIndex, base + symbol->Address, 0);
        return TRUE;
    }

    void pause(HANDLE thread)
    {
        DebugEvent stopped;
        stopped.kind      = DebugEvent::Kind::Stopped;
        const auto frames = walk(thread);
        for (const auto& entry : frames)
            stopped.frames.push_back(entry.first);
        if (!frames.empty())
        {
            const CONTEXT context = contextOf(thread);
            IMAGEHLP_STACK_FRAME scope{};
            scope.InstructionOffset = context.Rip;
            SymSetContext(process_, &scope, nullptr);
            Locals locals{this, &stopped.variables, context.Rsp, context.Rbp};
            SymEnumSymbols(process_, 0, "*", &NativeDebugger::local, &locals);
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            commands_.clear();
        }
        emit(std::move(stopped));

        for (;;)
        {
            if (quit_)
            {
                TerminateProcess(process_, 0);
                return;
            }
            applyBreakpointChanges();
            forwardOutput();
            std::optional<DebugCommand> next;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (!commands_.empty())
                {
                    next = commands_.front();
                    commands_.pop_front();
                }
            }
            if (next)
            {
                resume(*next, thread);
                emit({DebugEvent::Kind::Running, {}, {}, {}});
                return;
            }
            Sleep(15);
        }
    }

    void resume(DebugCommand command, HANDLE thread)
    {
        const CONTEXT context = contextOf(thread);
        const auto line       = lineAt(context.Rip);
        mode_                 = command;
        startRsp_             = context.Rsp;
        startLine_            = line ? line->number : 0;
        startFile_            = line ? line->file : fs::path();
        steps_                = 0;
        stepping_             = command != DebugCommand::Continue && line.has_value();

        if (stepping_ && command == DebugCommand::StepOut)
        {
            const auto frames = walk(thread);
            if (frames.size() > 1)
                runTo(frames[1].second.AddrPC.Offset);
            else
                stepping_ = false;
        }
        else if (stepping_)
        {
            stepOnce(thread);
            return;
        }
        if (const auto it = active_.find(context.Rip); it != active_.end())
        {
            patch(context.Rip, it->second, nullptr);
            rearm_ = context.Rip;
        }
        if (rearm_)
            singleStep(thread);
    }

    DebugLaunch launch_;
    GameOutput output_;
    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::atomic<int> started_{0};
    std::mutex mutex_;
    std::deque<DebugCommand> commands_;
    std::vector<Breakpoint> wanted_;
    bool changed_ = false;

    HANDLE process_  = nullptr;
    DWORD mainId_    = 0;
    DWORD64 scripts_ = 0;
    std::map<DWORD, HANDLE> threads_;
    std::map<DWORD64, std::uint8_t> active_;
    std::map<DWORD64, std::uint8_t> temporary_;
    DWORD64 rearm_ = 0;

    bool stepping_         = false;
    DebugCommand mode_     = DebugCommand::Continue;
    std::size_t startLine_ = 0;
    fs::path startFile_;
    DWORD64 startRsp_    = 0;
    DWORD64 previousRip_ = 0;
    DWORD64 previousRsp_ = 0;
    int steps_           = 0;
};

}

std::unique_ptr<Debugger> createNativeDebugger() { return std::make_unique<NativeDebugger>(); }

}

#endif
