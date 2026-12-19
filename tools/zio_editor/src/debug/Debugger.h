#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace zio_editor
{

struct DebugFrame
{
    std::string function;
    std::filesystem::path file;
    std::size_t line = 0;
};

struct DebugVariable
{
    std::string name;
    std::string value;
    int depth = 0;
};

struct DebugEvent
{
    enum class Kind
    {
        Stopped,
        Running,
        Output,
        Exited
    };

    Kind kind = Kind::Output;
    std::string text;
    std::vector<DebugFrame> frames;
    std::vector<DebugVariable> variables;
};

struct Breakpoint
{
    std::filesystem::path file;
    std::size_t line = 0;
};

struct DebugLaunch
{
    std::filesystem::path executable;
    std::filesystem::path projectRoot;
    std::filesystem::path scene;
    std::filesystem::path netcoredbg;
    std::vector<Breakpoint> breakpoints;
};

enum class DebugCommand
{
    Continue,
    StepOver,
    StepInto,
    StepOut,
};

class Debugger
{
public:
    virtual ~Debugger() = default;

    virtual bool start(const DebugLaunch& launch, std::string* error) = 0;
    virtual void command(DebugCommand command)                        = 0;
    virtual void setBreakpoints(std::vector<Breakpoint> breakpoints)  = 0;
    virtual void stop()                                               = 0;

    std::vector<DebugEvent> poll()
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        std::vector<DebugEvent> events;
        events.swap(events_);
        return events;
    }

protected:
    void emit(DebugEvent event)
    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        events_.push_back(std::move(event));
    }

private:
    std::mutex eventMutex_;
    std::vector<DebugEvent> events_;
};

std::unique_ptr<Debugger> createNativeDebugger();
std::unique_ptr<Debugger> createManagedDebugger();
std::unique_ptr<Debugger> createLuaDebugger();

}
