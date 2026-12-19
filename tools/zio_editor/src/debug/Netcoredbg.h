#pragma once

#include <filesystem>
#include <string>

namespace zio_editor
{

std::filesystem::path netcoredbgPath();
bool installNetcoredbg(std::string* error);

}
