#include "debug/DebugGame.h"
#include "debug/LuaHook.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>

#include "zio/core/Application.h"
#include "zio/pack/Package.h"
#include "zio/physics3d/World3D.h"
#include "zio/platform/Window.h"
#include "zio/render/Device.h"
#include "zio/scene/SceneStack.h"
#include "zio/scene3d/Scene3D.h"
#include "zio/scene3d/SceneIO3D.h"
#include "zio/scripting/DotNet.h"
#include "zio/scripting/Lua.h"
#include "zio/scripting/NativeScripts.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

void say(const std::string& text)
{
    std::printf("%s\n", text.c_str());
    std::fflush(stdout);
}

class DebugApp final : public zio::core::Application
{
public:
    explicit DebugApp(const DebugGameArgs& args) : args_(args) {}

protected:
    bool onInit() override
    {
        std::error_code ec;
        fs::current_path(args_.projectRoot, ec);
        std::string error;
        const fs::path native = zio::scripting::NativeScripts::debugDllPath(args_.projectRoot);
        if (fs::exists(native, ec) && !zio::scripting::NativeScripts::instance().load(native, &error))
            say("[error] " + error);
        const fs::path managed = args_.projectRoot / ".zio" / "csharp-debug" / "Scripts.dll";
        if (fs::exists(managed, ec))
        {
            auto& runtime = zio::scripting::DotNetRuntime::instance();
            if (!runtime.start(args_.projectRoot, &error) || !runtime.loadScripts(managed, &error))
                say("[error] " + error);
        }
        if (args_.lua)
            startLuaHook();
        const fs::path lua = zio::scripting::LuaRuntime::bundlePath(args_.projectRoot);
        if (fs::exists(lua, ec) && !zio::scripting::LuaRuntime::instance().loadScripts(lua, &error))
            say("[error] " + error);
        if (args_.managed && !args_.readyEvent.empty())
            if (const HANDLE ready = OpenEventW(SYNCHRONIZE, FALSE, args_.readyEvent.c_str()))
            {
                WaitForSingleObject(ready, 60000);
                CloseHandle(ready);
            }

        auto* scene = zio::scene::SceneStack::instance().run<zio::scene3d::Scene3D>();
        if (!zio::scene3d::loadScene3DFile(*scene, args_.scene.string(), &error))
        {
            say("No se pudo cargar la escena: " + error);
            return false;
        }
        return true;
    }

    void onAfterTick(float) override
    {
        for (const std::string& line : zio::scripting::DotNetRuntime::takeLog())
            say(line);
        const std::string request = zio::scripting::DotNetRuntime::takeSceneRequest();
        if (request.empty() || !zio::pack::isSafeArchivePath(request))
            return;
        zio::physics3d::World3D::instance().clear();
        auto* scene = zio::scene::SceneStack::instance().run<zio::scene3d::Scene3D>();
        std::string error;
        if (!zio::scene3d::loadScene3DFile(*scene, request, &error))
            say("No se pudo cargar la escena " + request + ": " + error);
    }

    void onRender(float) override
    {
        auto& device = zio::render::Device::instance();
        auto& window = zio::platform::Window::instance();
        device.beginFrame(zio::render::ClearColor{0.05f, 0.06f, 0.08f, 1.f});
        if (auto* scene = dynamic_cast<zio::scene3d::Scene3D*>(zio::scene::SceneStack::instance().current()))
            scene->draw(window.width(), window.height());
        device.endFrame();
    }

private:
    DebugGameArgs args_;
};

}

bool parseDebugGame(int argc, wchar_t** argv, DebugGameArgs& args)
{
    if (argc < 5 || std::wstring(argv[1]) != L"--depurar")
        return false;
    args.projectRoot = argv[2];
    args.scene       = argv[3];
    args.managed     = std::wstring(argv[4]) == L"cs";
    args.lua         = std::wstring(argv[4]) == L"lua";
    if (argc > 5)
        args.readyEvent = argv[5];
    return true;
}

int runDebugGame(const DebugGameArgs& args)
{
    zio::core::AppConfig config;
    config.title        = "Zio - depurando";
    config.windowWidth  = 960;
    config.windowHeight = 540;
    config.targetFps    = 60;
    config.enableAudio  = true;
    DebugApp app(args);
    return app.run(config) ? 0 : 1;
}

}
