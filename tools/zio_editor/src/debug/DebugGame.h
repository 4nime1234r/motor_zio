#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace zio_editor
{

struct DebugGameArgs
{
    std::filesystem::path projectRoot;
    std::filesystem::path scene;
    bool managed = false;
    bool lua     = false;
    std::filesystem::path::string_type readyEvent;
};

bool parseDebugGame(const std::vector<std::filesystem::path>& argv, DebugGameArgs& args);
int runDebugGame(const DebugGameArgs& args);

}
