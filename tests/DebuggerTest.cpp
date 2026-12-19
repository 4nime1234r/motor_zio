#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

#include "core/ProjectTemplates.h"
#include "debug/Debugger.h"
#include "debug/Netcoredbg.h"
#include "project/ProjectManager.h"
#include "zio/scripting/DotNet.h"
#include "zio/scripting/Lua.h"
#include "zio/scripting/NativeScripts.h"

namespace fs = std::filesystem;
using namespace zio_editor;

namespace
{

int failures = 0;

void check(bool condition, const std::string& what)
{
    std::cout << (condition ? "[ok]    " : "[FALLO] ") << what << std::endl;
    if (!condition)
        ++failures;
}

std::optional<DebugEvent> waitFor(Debugger& debugger, DebugEvent::Kind kind)
{
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (std::chrono::steady_clock::now() < limit)
    {
        for (DebugEvent& event : debugger.poll())
        {
            if (event.kind == DebugEvent::Kind::Output)
                std::cout << "        " << event.text << std::endl;
            if (event.kind == kind)
                return event;
            if (event.kind == DebugEvent::Kind::Exited)
            {
                std::cout << "        " << event.text << std::endl;
                return std::nullopt;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return std::nullopt;
}

bool has(const std::vector<DebugVariable>& variables, const std::string& name)
{
    for (const DebugVariable& variable : variables)
        if (variable.name == name)
            return true;
    return false;
}

std::size_t lineOf(const std::optional<DebugEvent>& event)
{
    return event && !event->frames.empty() ? event->frames.front().line : 0;
}

void exercise(Debugger& debugger, DebugLaunch launch, const std::string& label, std::size_t first)
{
    std::string error;
    check(debugger.start(launch, &error), label + ": iniciar " + error);

    auto stopped = waitFor(debugger, DebugEvent::Kind::Stopped);
    check(stopped.has_value(), label + ": se detiene en el punto de interrupción");
    if (!stopped)
        return;
    for (const DebugVariable& variable : stopped->variables)
        std::cout << "        " << std::string(static_cast<std::size_t>(variable.depth) * 2, ' ') << variable.name << " = "
                  << variable.value << std::endl;
    check(lineOf(stopped) == first, label + ": en la línea pedida");
    check(has(stopped->variables, "dt"), label + ": muestra los parámetros");
    check(has(stopped->variables, "vueltas"), label + ": muestra los campos");

    debugger.command(DebugCommand::StepOver);
    stopped = waitFor(debugger, DebugEvent::Kind::Stopped);
    check(lineOf(stopped) == first + 1, label + ": paso a paso (" + std::to_string(lineOf(stopped)) + ")");

    debugger.command(DebugCommand::StepInto);
    stopped = waitFor(debugger, DebugEvent::Kind::Stopped);
    check(stopped && stopped->frames.size() >= 2, label + ": entra en la función (" + std::to_string(lineOf(stopped)) + ")");

    debugger.command(DebugCommand::StepOut);
    stopped = waitFor(debugger, DebugEvent::Kind::Stopped);
    check(lineOf(stopped) >= first + 1 && lineOf(stopped) <= first + 2,
          label + ": sale de la función (" + std::to_string(lineOf(stopped)) + ")");

    debugger.command(DebugCommand::Continue);
    stopped = waitFor(debugger, DebugEvent::Kind::Stopped);
    check(lineOf(stopped) == first, label + ": continúa al siguiente fotograma (" + std::to_string(lineOf(stopped)) + ")");

    debugger.setBreakpoints({});
    debugger.command(DebugCommand::Continue);
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    bool again = false;
    for (const DebugEvent& event : debugger.poll())
        again = again || event.kind == DebugEvent::Kind::Stopped;
    check(!again, label + ": sin puntos no vuelve a parar");
    debugger.stop();
}

}

int main()
{
    const fs::path base = fs::current_path() / "debugger_test";
    std::error_code cleared;
    fs::remove_all(base, cleared);
    fs::create_directories(base);

    ProjectManager project;
    std::string error;
    std::string scene;
    if (!project.createProject(base, "p", &error) ||
        !applyProjectTemplate(project.rootDir(), ProjectTemplate::CppScript, &scene, &error))
    {
        std::cerr << error << std::endl;
        return 1;
    }
    const fs::path scripts = project.rootDir() / "assets" / "scripts";
    const fs::path cpp     = scripts / "Girar.cpp";
    std::ofstream(cpp, std::ios::binary | std::ios::trunc) << R"(#include "zio/scene3d/Node3D.h"
#include "zio/scripting/Script.h"

class Girar : public zio::scripting::Script
{
public:
    int vueltas = 7;

    float mitad(float valor)
    {
        return valor * 0.5f;
    }

    void onUpdate(float dt) override
    {
        float doble = dt * 2.f;
        float resto = mitad(doble);
        vueltas += resto > 100.f ? 1 : 0;
    }
};

ZIO_SCRIPT(Girar)
)";

    const auto print = [](const std::string& line) { std::cout << "        " << line << std::endl; };
    std::string problem;
    if (!zio::scripting::NativeScripts::toolchainAvailable(&problem) ||
        !zio::scripting::NativeScripts::buildScripts(project.rootDir(), print, &problem, "zio_editor.exe", nullptr, true))
    {
        std::cout << "[omitida] " << problem << std::endl;
        return 77;
    }

    const fs::path lua = scripts / "Girar.lua";
    std::ofstream(lua, std::ios::binary | std::ios::trunc) << R"(local Girar = {}

local function mitad(valor)
    return valor * 0.5
end

function Girar:onStart()
    self.vueltas = 7
end

function Girar:onUpdate(dt)
    local doble = dt * 2
    local resto = mitad(doble)
    self.vueltas = self.vueltas + (resto > 100 and 1 or 0)
end

return Girar
)";

    DebugLaunch launch;
    launch.executable  = ZIO_EDITOR_EXE;
    launch.projectRoot = project.rootDir();
    launch.scene       = project.rootDir() / scene;
    launch.breakpoints = {{cpp, 16}};
    {
        auto debugger = createNativeDebugger();
        exercise(*debugger, launch, "C++", 16);
    }

    if (std::getenv("ZIO_INSTALAR_NETCOREDBG"))
        check(installNetcoredbg(&problem), "instalar netcoredbg " + problem);
    launch.netcoredbg = netcoredbgPath();
    if (!fs::exists(launch.netcoredbg))
        std::cout << "[omitida] C#: no está netcoredbg" << std::endl;
    else
    {
        fs::remove(cpp);
        std::error_code removed;
        fs::remove(zio::scripting::NativeScripts::debugDllPath(project.rootDir()), removed);
        const fs::path cs = scripts / "Girar.cs";
        std::ofstream(cs, std::ios::binary | std::ios::trunc) << R"(using Zio;

public class Girar : Script
{
    public int vueltas = 7;

    float Mitad(float valor)
    {
        return valor * 0.5f;
    }

    public override void OnUpdate(float dt)
    {
        float doble = dt * 2f;
        float resto = Mitad(doble);
        vueltas += resto > 100f ? 1 : 0;
    }
}
)";
        auto& runtime = zio::scripting::DotNetRuntime::instance();
        if (!runtime.start(project.rootDir(), &problem) ||
            !zio::scripting::DotNetRuntime::buildScripts(project.rootDir(), print, &problem, true))
            check(false, "C#: compilar " + problem);
        else
        {
            launch.breakpoints = {{cs, 14}};
            auto debugger      = createManagedDebugger();
            exercise(*debugger, launch, "C#", 14);
        }
    }

    std::error_code gone;
    fs::remove(zio::scripting::NativeScripts::debugDllPath(project.rootDir()), gone);
    fs::remove(project.rootDir() / ".zio" / "csharp-debug" / "Scripts.dll", gone);
    if (!zio::scripting::LuaRuntime::buildScripts(project.rootDir(), print, &problem))
        check(false, "Lua: compilar " + problem);
    else
    {
        launch.breakpoints = {{lua, 12}};
        auto debugger      = createLuaDebugger();
        exercise(*debugger, launch, "Lua", 12);
    }

    fs::remove(lua, gone);
    fs::remove(zio::scripting::LuaRuntime::bundlePath(project.rootDir()), gone);
    for (const auto& [body, expected] : {std::pair<const char*, const char*>{"int* nada = nullptr;\n        *nada = 1;", "Girar.cpp(8): error CPP en onUpdate de Girar: acceso a memoria"},
                                         {"int uno = 1;\n        if (uno) throw std::runtime_error(\"boom\");", "Girar.cpp(8): error CPP en onUpdate de Girar: excepcion: boom"}})
    {
        std::ofstream(cpp, std::ios::binary | std::ios::trunc)
            << "#include <stdexcept>\n#include \"zio/scripting/Script.h\"\n\nclass Girar : public zio::scripting::Script\n{\n    void onUpdate(float) override {\n        "
            << body << "\n    }\n};\n\nZIO_SCRIPT(Girar)\n";
        if (!zio::scripting::NativeScripts::buildScripts(project.rootDir(), print, &problem, "zio_editor.exe", nullptr, true))
        {
            check(false, "C++ que falla: compilar " + problem);
            continue;
        }
        launch.breakpoints.clear();
        auto debugger = createNativeDebugger();
        check(debugger->start(launch, &problem), "C++ que falla: iniciar " + problem);
        bool reported = false;
        for (int i = 0; i < 400 && !reported; ++i)
        {
            for (const DebugEvent& event : debugger->poll())
            {
                if (event.kind == DebugEvent::Kind::Output)
                    std::cout << "        " << event.text << std::endl;
                reported = reported || event.text.find(expected) != std::string::npos;
                if (event.kind == DebugEvent::Kind::Stopped)
                    debugger->command(DebugCommand::Continue);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        check(reported, std::string("un script de C++ que falla se registra con archivo y linea: ") + expected);
        debugger->stop();
    }

    return failures == 0 ? 0 : 1;
}
