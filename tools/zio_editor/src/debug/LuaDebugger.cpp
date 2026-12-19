#include "debug/Debugger.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <thread>

#include "debug/GameOutput.h"
#include "debug/LuaProtocol.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

#if defined(_WIN32)
std::wstring quote(const fs::path& path) { return L"\"" + path.wstring() + L"\""; }
#endif

std::vector<std::string> fields(const std::string& line)
{
    std::vector<std::string> out(1);
    for (const char c : line)
        if (c == '\t')
            out.emplace_back();
        else
            out.back() += c;
    return out;
}

std::size_t number(const std::string& text)
{
    std::size_t value = 0;
    for (const char c : text)
        if (c >= '0' && c <= '9' && value < 100000000)
            value = value * 10 + static_cast<std::size_t>(c - '0');
    return value;
}

class LuaDebugger final : public Debugger
{
public:
    ~LuaDebugger() override { stop(); }

#if defined(_WIN32)
    bool start(const DebugLaunch& launch, std::string* error) override
    {
        stop();
        const auto fail = [&]() {
            if (error)
                *error = "No se pudo iniciar el juego para depurarlo.";
            return false;
        };

        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        HANDLE read  = nullptr;
        HANDLE write = nullptr;
        if (!CreatePipe(&read, &write, &security, 1 << 16))
            return fail();
        SetHandleInformation(write, HANDLE_FLAG_INHERIT, 0);

        std::wstring command = quote(launch.executable) + L" --depurar " + quote(launch.projectRoot) + L" " +
                               quote(launch.scene) + L" lua";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION info{};
        bool created = output_.open(startup);
        startup.hStdInput = read;
        created = created && CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                            launch.projectRoot.c_str(), &startup, &info);
        CloseHandle(read);
        output_.launched();
        if (!created)
        {
            CloseHandle(write);
            output_.close();
            return fail();
        }
        CloseHandle(info.hThread);
        process_ = info.hProcess;
        input_   = write;
        quit_    = false;
        sendBreakpoints(launch.breakpoints);
        thread_ = std::thread([this]() { run(); });
        return true;
    }

#else
    bool start(const DebugLaunch& launch, std::string* error) override
    {
        stop();
        if (!zio::process::spawn({launch.executable.string(), "--depurar", launch.projectRoot.string(), launch.scene.string(), "lua"},
                                 launch.projectRoot, true, true, game_))
        {
            if (error)
                *error = "No se pudo iniciar el juego para depurarlo.";
            return false;
        }
        output_.attach(game_.out);
        game_.out = -1;
        quit_     = false;
        sendBreakpoints(launch.breakpoints);
        thread_ = std::thread([this]() { run(); });
        return true;
    }

#endif

    void command(DebugCommand command) override
    {
        const char* word = command == DebugCommand::Continue   ? "continue"
                           : command == DebugCommand::StepOver ? "over"
                           : command == DebugCommand::StepInto ? "into"
                                                               : "out";
        send(std::string(word) + "\n");
        emit({DebugEvent::Kind::Running, {}, {}, {}});
    }

    void setBreakpoints(std::vector<Breakpoint> breakpoints) override { sendBreakpoints(breakpoints); }

#if defined(_WIN32)
    void stop() override
    {
        quit_ = true;
        if (process_)
            TerminateProcess(process_, 0);
        if (thread_.joinable())
            thread_.join();
        std::lock_guard<std::mutex> lock(inputMutex_);
        if (input_)
            CloseHandle(input_);
        if (process_)
            CloseHandle(process_);
        input_   = nullptr;
        process_ = nullptr;
        output_.close();
    }
#else
    void stop() override
    {
        quit_ = true;
        if (thread_.joinable())
            thread_.join();
        std::lock_guard<std::mutex> lock(inputMutex_);
        zio::process::terminate(game_);
        output_.close();
    }
#endif

private:
#if defined(_WIN32)
    void send(const std::string& text)
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        DWORD written = 0;
        if (input_)
            WriteFile(input_, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    }

    bool ended() { return WaitForSingleObject(process_, 20) == WAIT_OBJECT_0; }
#else
    void send(const std::string& text)
    {
        std::lock_guard<std::mutex> lock(inputMutex_);
        zio::process::writeAll(game_.in, text);
    }

    bool ended()
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        std::lock_guard<std::mutex> lock(inputMutex_);
        return zio::process::finished(game_);
    }
#endif

    void sendBreakpoints(const std::vector<Breakpoint>& breakpoints)
    {
        std::string lines;
        std::size_t count = 0;
        for (const Breakpoint& point : breakpoints)
        {
            if (point.file.extension() != ".lua")
                continue;
            const std::u8string path = point.file.generic_u8string();
            lines += std::to_string(point.line) + "\t" + std::string(path.begin(), path.end()) + "\n";
            ++count;
        }
        send("points\t" + std::to_string(count) + "\n" + lines);
    }

    void run()
    {
        DebugEvent stopped;
        bool stopping = false;
        while (!quit_)
        {
            const bool over = ended();
            for (const std::string& line : output_.lines())
            {
                if (line.empty() || line.front() != kLuaMark)
                {
                    emit({DebugEvent::Kind::Output, line, {}, {}});
                    continue;
                }
                const std::vector<std::string> parts = fields(line.substr(1));
                if (parts[0] == "stop")
                {
                    stopped      = {};
                    stopped.kind = DebugEvent::Kind::Stopped;
                    stopping     = true;
                }
                else if (stopping && parts[0] == "frame" && parts.size() == 4)
                    stopped.frames.push_back(
                        {parts[1], fs::path(std::u8string(parts[3].begin(), parts[3].end())), number(parts[2])});
                else if (stopping && parts[0] == "variable" && parts.size() == 4)
                    stopped.variables.push_back({parts[2], parts[3], static_cast<int>(number(parts[1]))});
                else if (stopping && parts[0] == "end")
                {
                    stopping = false;
                    emit(std::move(stopped));
                }
            }
            if (over)
            {
                emit({DebugEvent::Kind::Exited, "Depuración terminada.", {}, {}});
                return;
            }
        }
    }

    GameOutput output_;
    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::mutex inputMutex_;
#if defined(_WIN32)
    HANDLE input_   = nullptr;
    HANDLE process_ = nullptr;
#else
    zio::process::Child game_;
#endif
};

}

std::unique_ptr<Debugger> createLuaDebugger()
{
    return std::make_unique<LuaDebugger>();
}

}
