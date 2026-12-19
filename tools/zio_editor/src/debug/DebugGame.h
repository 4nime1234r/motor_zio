#pragma once

#include <filesystem>
#include <string>

namespace zio_editor
{

struct DebugGameArgs
{
    std::filesystem::path projectRoot;
    std::filesystem::path scene;
    bool managed = false;
    bool lua     = false;
    std::wstring readyEvent;
};

bool parseDebugGame(int argc, wchar_t** argv, DebugGameArgs& args);
int runDebugGame(const DebugGameArgs& args);

}
