#include "EditorApp.h"
#include "debug/DebugGame.h"
#include "PlayerApp.h"

#include <windows.h>

#include <shellapi.h>

int main(int argc, char** argv)
{
    int wideCount = 0;
    if (wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &wideCount))
    {
        zio_editor::DebugGameArgs game;
        const bool debugging = zio_editor::parseDebugGame(wideCount, wide, game);
        LocalFree(wide);
        if (debugging)
            return zio_editor::runDebugGame(game);
    }

    if (const auto launch = zio_player::detectLaunch(argc, argv))
        return zio_player::run(*launch);

    zio_editor::EditorApp app;
    if (argc > 1)
        app.setStartupProject(argv[1]);

    zio::core::AppConfig config;
    config.title        = "Editor de Zio";
    config.windowWidth  = 1600;
    config.windowHeight = 900;
    config.targetFps    = 144;
    config.enableAudio   = false;
    config.enablePhysics = false;

    app.run(config);
    return 0;
}
