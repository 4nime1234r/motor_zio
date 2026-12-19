#include "EditorApp.h"
#include "debug/DebugGame.h"
#include "PlayerApp.h"

#if defined(_WIN32)
#include <windows.h>

#include <shellapi.h>
#endif

#include <vector>

int main(int argc, char** argv)
{
    std::vector<std::filesystem::path> arguments;
#if defined(_WIN32)
    int wideCount = 0;
    if (wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &wideCount))
    {
        arguments.assign(wide, wide + wideCount);
        LocalFree(wide);
    }
#else
    arguments.assign(argv, argv + argc);
#endif
    zio_editor::DebugGameArgs game;
    if (zio_editor::parseDebugGame(arguments, game))
        return zio_editor::runDebugGame(game);

    if (const auto launch = zio_player::detectLaunch(argc, argv))
        return zio_player::run(*launch);

    zio_editor::EditorApp app;
    if (argc > 1)
        app.setStartupProject(argv[1]);

    zio::core::AppConfig config;
    config.title        = "Zio";
    config.windowWidth  = 1600;
    config.windowHeight = 900;
    config.targetFps    = 144;
    config.enableAudio   = false;
    config.enablePhysics = false;

    app.run(config);
    return 0;
}
