#pragma once

#include <string>
#include <vector>

namespace zio::scripting::host
{

void pushLog(std::string line);
std::vector<std::string> takeLog();
void requestScene(std::string path);
std::string takeSceneRequest();

}
