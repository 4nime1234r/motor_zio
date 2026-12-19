#include "debug/Debugger.h"
#include "debug/GameOutput.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <map>
#include <optional>
#include <thread>

#include "internal/Json.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

std::string utf8(const fs::path& path)
{
    const std::u8string text = fs::path(path).make_preferred().u8string();
    return std::string(text.begin(), text.end());
}

std::string quoted(const std::string& text)
{
    std::string out;
    zio::json::writeString(out, text);
    return out;
}

const zio::json::Value* member(const zio::json::Value* value, const char* key)
{
    return value ? value->find(key) : nullptr;
}

std::string textOf(const zio::json::Value* value)
{
    const auto* text = value ? std::get_if<std::string>(&value->v) : nullptr;
    return text ? *text : std::string();
}

long long numberOf(const zio::json::Value* value)
{
    const auto* number = value ? std::get_if<double>(&value->v) : nullptr;
    return number ? static_cast<long long>(*number) : 0;
}

const zio::json::Array* arrayOf(const zio::json::Value* value)
{
    return value ? std::get_if<zio::json::Array>(&value->v) : nullptr;
}

void nap(int milliseconds) { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }

class ManagedDebugger final : public Debugger
{
public:
    explicit ManagedDebugger(bool native = false) : native_(native) {}
    ~ManagedDebugger() override { stop(); }

#if defined(_WIN32)
    bool start(const DebugLaunch& launch, std::string* error) override
    {
        stop();
        launch_ = launch;
        wanted_ = launch.breakpoints;
        quit_   = false;
        const auto fail = [&](const char* message) {
            if (error)
                *error = message;
            closeAll();
            return false;
        };

        const std::wstring eventName =
            L"ZioDepurar_" + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(GetTickCount64());
        ready_ = CreateEventW(nullptr, TRUE, FALSE, eventName.c_str());

        std::wstring command = L"\"" + launch.executable.wstring() + L"\" --depurar \"" + launch.projectRoot.wstring() +
                               L"\" \"" + launch.scene.wstring() + L"\" cs " + eventName;
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION game{};
        if (!ready_ || !gameOutput_.open(startup) ||
            !CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, launch.projectRoot.c_str(),
                            &startup, &game))
            return fail("No se pudo iniciar el juego para depurarlo.");
        gameOutput_.launched();
        CloseHandle(game.hThread);
        game_   = game.hProcess;
        gameId_ = game.dwProcessId;

        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        HANDLE childIn  = nullptr;
        HANDLE childOut = nullptr;
        if (!CreatePipe(&childIn, &input_, &security, 0) || !CreatePipe(&output_, &childOut, &security, 0))
            return fail("No se pudieron crear las tuberías del depurador.");
        SetHandleInformation(input_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(output_, HANDLE_FLAG_INHERIT, 0);

        std::wstring debugger = L"\"" + launch.netcoredbg.wstring() + L"\" --interpreter=vscode";
        STARTUPINFOW pipes{};
        pipes.cb         = sizeof(pipes);
        pipes.dwFlags    = STARTF_USESTDHANDLES;
        pipes.hStdInput  = childIn;
        pipes.hStdOutput = childOut;
        pipes.hStdError  = childOut;
        PROCESS_INFORMATION tool{};
        const BOOL created =
            CreateProcessW(nullptr, debugger.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &pipes, &tool);
        CloseHandle(childIn);
        CloseHandle(childOut);
        if (!created)
            return fail("No se pudo ejecutar netcoredbg.");
        CloseHandle(tool.hThread);
        tool_ = tool.hProcess;

        thread_ = std::thread([this]() { run(); });
        return true;
    }

#else
    bool start(const DebugLaunch& launch, std::string* error) override
    {
        stop();
        launch_ = launch;
        wanted_ = launch.breakpoints;
        quit_   = false;
        const auto fail = [&](const char* message) {
            if (error)
                *error = message;
            closeAll();
            return false;
        };
        if (native_ && zio::process::findInPath("gdb").empty())
            return fail("Falta gdb para depurar C++ (por ejemplo: sudo apt install gdb).");
        if (!zio::process::spawn({launch.executable.string(), "--depurar", launch.projectRoot.string(), launch.scene.string(),
                                  native_ ? "cpp" : "cs", "stdin"},
                                 launch.projectRoot, true, true, game_))
            return fail("No se pudo iniciar el juego para depurarlo.");
        gameId_ = game_.pid;
        gameOutput_.attach(game_.out);
        game_.out = -1;
        const std::vector<std::string> adapter =
            native_ ? std::vector<std::string>{"gdb", "-q", "-nx", "-iex", "set debuginfod enabled off", "-i", "dap"}
                    : std::vector<std::string>{launch.netcoredbg.string(), "--interpreter=vscode"};
        if (!zio::process::spawn(adapter, launch.projectRoot, true, true, tool_))
            return fail(native_ ? "No se pudo ejecutar gdb." : "No se pudo ejecutar netcoredbg.");
        thread_ = std::thread([this]() { run(); });
        return true;
    }
#endif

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
        closeAll();
    }

private:
#if defined(_WIN32)
    void closeAll()
    {
        for (HANDLE* process : {&tool_, &game_})
            if (*process)
            {
                TerminateProcess(*process, 0);
                WaitForSingleObject(*process, 2000);
                CloseHandle(*process);
                *process = nullptr;
            }
        for (HANDLE* handle : {&input_, &output_, &ready_})
            if (*handle)
            {
                CloseHandle(*handle);
                *handle = nullptr;
            }
        gameOutput_.close();
        buffer_.clear();
        pending_.clear();
        commands_.clear();
        thread_id_ = 0;
    }

    void writeTool(const std::string& message)
    {
        DWORD written = 0;
        WriteFile(input_, message.data(), static_cast<DWORD>(message.size()), &written, nullptr);
    }

    bool readTool()
    {
        DWORD available = 0;
        if (!PeekNamedPipe(output_, nullptr, 0, nullptr, &available, nullptr) || available == 0)
            return false;
        char chunk[4096];
        DWORD read = 0;
        if (!ReadFile(output_, chunk, sizeof(chunk), &read, nullptr) || read == 0)
            return false;
        buffer_.append(chunk, read);
        return true;
    }

    bool alive()
    {
        return WaitForSingleObject(game_, 0) == WAIT_TIMEOUT && WaitForSingleObject(tool_, 0) == WAIT_TIMEOUT;
    }

    void letGameRun() { SetEvent(ready_); }
#else
    void closeAll()
    {
        zio::process::terminate(tool_);
        zio::process::terminate(game_);
        gameOutput_.close();
        buffer_.clear();
        pending_.clear();
        commands_.clear();
        thread_id_ = 0;
    }

    void writeTool(const std::string& message) { zio::process::writeAll(tool_.in, message); }

    bool readTool() { return zio::process::readAvailable(tool_.out, buffer_); }

    bool alive() { return !zio::process::finished(game_) && !zio::process::finished(tool_); }

    void letGameRun() { zio::process::writeAll(game_.in, "go\n"); }
#endif

    long long request(const std::string& command, const std::string& arguments)
    {
        const long long sequence = ++sequence_;
        const std::string body = "{\"seq\":" + std::to_string(sequence) + ",\"type\":\"request\",\"command\":\"" + command +
                                 "\",\"arguments\":" + arguments + "}";
        const std::string message = "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
        writeTool(message);
        return sequence;
    }

    std::optional<zio::json::Value> receive()
    {
        for (;;)
        {
            const std::size_t header = buffer_.find("\r\n\r\n");
            const std::size_t length = buffer_.find("Content-Length:");
            if (header != std::string::npos && length != std::string::npos && length < header)
            {
                const std::size_t size = std::strtoull(buffer_.c_str() + length + 15, nullptr, 10);
                if (buffer_.size() >= header + 4 + size)
                {
                    const std::string body = buffer_.substr(header + 4, size);
                    buffer_.erase(0, header + 4 + size);
                    zio::json::Value value;
                    std::string error;
                    if (zio::json::Parser(body).parse(value, error))
                        return value;
                    continue;
                }
            }
            if (!readTool())
                return std::nullopt;
        }
    }

    std::optional<zio::json::Value> call(const std::string& command, const std::string& arguments = "{}")
    {
        const long long sequence = request(command, arguments);
        const auto limit         = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (!quit_ && std::chrono::steady_clock::now() < limit)
        {
            auto message = receive();
            if (!message)
            {
                if (!alive())
                    break;
                nap(5);
                continue;
            }
            if (textOf(member(&*message, "type")) == "response" && numberOf(member(&*message, "request_seq")) == sequence)
                return message;
            pending_.push_back(std::move(*message));
        }
        return std::nullopt;
    }

    void sendBreakpoints()
    {
        std::vector<Breakpoint> wanted;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            wanted   = wanted_;
            changed_ = false;
        }
        std::map<std::string, std::string> files;
        for (const std::string& file : sent_)
            files[file] = "";
        for (const Breakpoint& breakpoint : wanted)
        {
            std::string& lines = files[utf8(breakpoint.file)];
            lines += (lines.empty() ? "" : ",") + std::string("{\"line\":") + std::to_string(breakpoint.line) + "}";
        }
        sent_.clear();
        for (const auto& [file, lines] : files)
        {
            call("setBreakpoints", "{\"source\":{\"path\":" + quoted(file) + "},\"breakpoints\":[" + lines + "]}");
            if (!lines.empty())
                sent_.push_back(file);
        }
    }

    void inspect(long long thread)
    {
        thread_id_ = thread;
        DebugEvent stopped;
        stopped.kind      = DebugEvent::Kind::Stopped;
        const auto trace  = call("stackTrace", "{\"threadId\":" + std::to_string(thread) + ",\"startFrame\":0,\"levels\":32}");
        long long frameId = -1;
        if (trace)
            if (const auto* frames = arrayOf(member(member(&*trace, "body"), "stackFrames")))
                for (const zio::json::Value& frame : *frames)
                {
                    const std::string path = textOf(member(member(&frame, "source"), "path"));
                    if (path.empty())
                        continue;
                    if (frameId < 0)
                        frameId = numberOf(member(&frame, "id"));
                    DebugFrame info;
                    info.function = textOf(member(&frame, "name"));
                    info.file     = fs::path(std::u8string(path.begin(), path.end()));
                    info.line     = static_cast<std::size_t>(numberOf(member(&frame, "line")));
                    stopped.frames.push_back(info);
                }
        if (frameId >= 0)
            if (const auto scopes = call("scopes", "{\"frameId\":" + std::to_string(frameId) + "}"))
                if (const auto* list = arrayOf(member(member(&*scopes, "body"), "scopes")))
                    for (const zio::json::Value& scope : *list)
                        if (textOf(member(&scope, "name")) != "Registers")
                            variables(stopped.variables, numberOf(member(&scope, "variablesReference")), 0);
        emit(std::move(stopped));
    }

    void variables(std::vector<DebugVariable>& out, long long reference, int depth)
    {
        if (reference <= 0 || out.size() >= 200)
            return;
        const auto reply = call("variables", "{\"variablesReference\":" + std::to_string(reference) + "}");
        if (!reply)
            return;
        if (const auto* list = arrayOf(member(member(&*reply, "body"), "variables")))
            for (const zio::json::Value& variable : *list)
            {
                const std::string name = textOf(member(&variable, "name"));
                if (native_ && depth == 1 && name == "value" && list->size() == 1)
                {
                    variables(out, numberOf(member(&variable, "variablesReference")), depth);
                    continue;
                }
                out.push_back({name, textOf(member(&variable, "value")), depth});
                if (depth == 0 && name == "this")
                    variables(out, numberOf(member(&variable, "variablesReference")), depth + 1);
            }
    }

    void forwardOutput()
    {
        for (std::string& line : gameOutput_.lines())
            emit({DebugEvent::Kind::Output, std::move(line), {}, {}});
    }

    void run()
    {
        const auto finish = [this](const std::string& text) { emit({DebugEvent::Kind::Exited, text, {}, {}}); };
        sequence_         = 0;
        sent_.clear();

        if (!call("initialize", "{\"adapterID\":\"coreclr\",\"linesStartAt1\":true,\"columnsStartAt1\":true,"
                                "\"pathFormat\":\"path\"}"))
            return finish(native_ ? "gdb no responde (hace falta la versión 14 o posterior)." : "netcoredbg no responde.");

        if (native_)
            request("attach", "{\"pid\":" + std::to_string(gameId_) + "}");
        else
        {
            bool attached = false;
            for (int attempt = 0; attempt < 100 && !attached && !quit_ && alive(); ++attempt)
            {
                nap(150);
                const auto reply = call("attach", "{\"processId\":" + std::to_string(gameId_) + "}");
                const auto* ok   = reply ? member(&*reply, "success") : nullptr;
                const auto* flag = ok ? std::get_if<bool>(&ok->v) : nullptr;
                attached         = flag && *flag;
            }
            if (!attached)
                return finish("No se pudo conectar el depurador de C# al juego.");
        }
        sendBreakpoints();
        call("configurationDone");
        letGameRun();

        while (!quit_ && alive())
        {
            bool changed = false;
            std::optional<DebugCommand> next;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                changed = changed_;
                if (!commands_.empty())
                {
                    next = commands_.front();
                    commands_.pop_front();
                }
            }
            forwardOutput();
            if (changed)
                sendBreakpoints();
            if (next && thread_id_)
            {
                const char* name = *next == DebugCommand::Continue   ? "continue"
                                   : *next == DebugCommand::StepOver ? "next"
                                   : *next == DebugCommand::StepInto ? "stepIn"
                                                                     : "stepOut";
                emit({DebugEvent::Kind::Running, {}, {}, {}});
                call(name, "{\"threadId\":" + std::to_string(thread_id_) + "}");
            }

            std::optional<zio::json::Value> message;
            if (!pending_.empty())
            {
                message = std::move(pending_.front());
                pending_.pop_front();
            }
            else
                message = receive();
            if (!message)
            {
                nap(10);
                continue;
            }
            const std::string event = textOf(member(&*message, "event"));
            const auto* body        = member(&*message, "body");
            if (event == "stopped")
            {
                const std::string reason = textOf(member(body, "reason"));
                if (native_ && reason != "breakpoint" && reason != "step")
                    call("continue", "{\"threadId\":" + std::to_string(numberOf(member(body, "threadId"))) + "}");
                else
                    inspect(numberOf(member(body, "threadId")));
            }
            else if (event == "output")
                emit({DebugEvent::Kind::Output, textOf(member(body, "output")), {}, {}});
            else if (event == "terminated" || event == "exited")
                break;
        }
        forwardOutput();
        finish("Depuración terminada.");
    }

    DebugLaunch launch_;
    GameOutput gameOutput_;
    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::mutex mutex_;
    std::deque<DebugCommand> commands_;
    std::vector<Breakpoint> wanted_;
    bool changed_ = false;

    const bool native_;
#if defined(_WIN32)
    HANDLE game_   = nullptr;
    HANDLE tool_   = nullptr;
    HANDLE input_  = nullptr;
    HANDLE output_ = nullptr;
    HANDLE ready_  = nullptr;
    DWORD gameId_  = 0;
#else
    zio::process::Child game_;
    zio::process::Child tool_;
    long long gameId_ = 0;
#endif
    std::string buffer_;
    std::deque<zio::json::Value> pending_;
    std::vector<std::string> sent_;
    long long sequence_  = 0;
    long long thread_id_ = 0;
};

}

std::unique_ptr<Debugger> createManagedDebugger() { return std::make_unique<ManagedDebugger>(); }

#if !defined(_WIN32)
std::unique_ptr<Debugger> createNativeDebugger() { return std::make_unique<ManagedDebugger>(true); }
#endif

}
