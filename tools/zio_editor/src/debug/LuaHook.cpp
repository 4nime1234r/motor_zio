#include "debug/LuaHook.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>

#include "debug/LuaProtocol.h"
#include "zio/scripting/Lua.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

enum class Step
{
    None,
    Over,
    Into,
    Out
};

struct Session
{
    std::mutex mutex;
    std::condition_variable changed;
    std::set<std::pair<std::string, std::size_t>> points;
    std::deque<std::string> commands;
    bool ready  = false;
    bool closed = false;
    Step step   = Step::None;
    int depth   = 0;
};

Session& session()
{
    static Session* value = new Session;
    return *value;
}

std::string key(const fs::path& path)
{
    std::error_code ec;
    fs::path full = fs::weakly_canonical(path, ec);
#if defined(_WIN32)
    std::wstring text = (ec ? path : full).generic_wstring();
    CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
    const std::u8string out = fs::path(text).generic_u8string();
#else
    const std::u8string out = (ec ? path : full).generic_u8string();
#endif
    return std::string(out.begin(), out.end());
}

bool readLine(std::string& line)
{
    static std::string pending;
    for (;;)
    {
        const std::size_t end = pending.find('\n');
        if (end != std::string::npos)
        {
            line = pending.substr(0, end);
            pending.erase(0, end + 1);
            return true;
        }
        char buffer[1024];
#if defined(_WIN32)
        DWORD read = 0;
        if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), buffer, sizeof(buffer), &read, nullptr) || read == 0)
            return false;
#else
        const ssize_t read = ::read(STDIN_FILENO, buffer, sizeof(buffer));
        if (read <= 0)
            return false;
#endif
        pending.append(buffer, static_cast<std::size_t>(read));
    }
}

void listen()
{
    Session& s = session();
    std::string line;
    while (readLine(line))
    {
        if (line.rfind("points\t", 0) == 0)
        {
            std::set<std::pair<std::string, std::size_t>> points;
            const int count = std::atoi(line.c_str() + 7);
            for (int i = 0; i < count && readLine(line); ++i)
            {
                const std::size_t tab = line.find('\t');
                if (tab == std::string::npos)
                    continue;
                const std::u8string path(line.begin() + static_cast<std::ptrdiff_t>(tab) + 1, line.end());
                points.emplace(key(fs::path(path)), static_cast<std::size_t>(std::atoi(line.c_str())));
            }
            std::lock_guard<std::mutex> lock(s.mutex);
            s.points = std::move(points);
            s.ready  = true;
        }
        else
        {
            std::lock_guard<std::mutex> lock(s.mutex);
            s.commands.push_back(line);
        }
        s.changed.notify_all();
    }
    std::lock_guard<std::mutex> lock(s.mutex);
    s.closed = true;
    s.changed.notify_all();
}

std::string flat(std::string text)
{
    std::replace_if(text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r' || c == kLuaMark; }, ' ');
    return text;
}

void send(const std::string& text) { std::printf("%c%s\n", kLuaMark, text.c_str()); }

void onLine(const fs::path& file, std::size_t line, int depth, const zio::scripting::LuaInspect& inspect)
{
    Session& s = session();
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        if (s.closed)
            return;
        const bool stepped = s.step == Step::Into || (s.step == Step::Over && depth <= s.depth) ||
                             (s.step == Step::Out && depth < s.depth);
        if (!stepped && (s.points.empty() || !s.points.count({key(file), line})))
            return;
        s.step = Step::None;
        s.commands.clear();
    }

    std::vector<zio::scripting::LuaFrame> frames;
    std::vector<zio::scripting::LuaVariable> variables;
    inspect(frames, variables);
    send("stop");
    for (const auto& frame : frames)
    {
        const std::u8string path = frame.file.generic_u8string();
        send("frame\t" + flat(frame.function) + "\t" + std::to_string(frame.line) + "\t" + std::string(path.begin(), path.end()));
    }
    for (const auto& variable : variables)
        send("variable\t" + std::to_string(variable.depth) + "\t" + flat(variable.name) + "\t" + flat(variable.value));
    send("end");
    std::fflush(stdout);

    std::unique_lock<std::mutex> lock(s.mutex);
    s.changed.wait(lock, [&]() { return s.closed || !s.commands.empty(); });
    if (s.commands.empty())
        return;
    const std::string command = s.commands.front();
    s.commands.pop_front();
    s.step  = command == "over" ? Step::Over : command == "into" ? Step::Into : command == "out" ? Step::Out : Step::None;
    s.depth = depth;
}

}

void startLuaHook()
{
    std::thread(listen).detach();
    Session& s = session();
    std::unique_lock<std::mutex> lock(s.mutex);
    s.changed.wait_for(lock, std::chrono::seconds(10), [&]() { return s.ready || s.closed; });
    lock.unlock();
    zio::scripting::LuaRuntime::instance().setLineHook(onLine);
}

}
