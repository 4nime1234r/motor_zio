#include "scripting/Host.h"

#include <mutex>

namespace zio::scripting::host
{

namespace
{

std::mutex gMutex;
std::vector<std::string> gLog;
std::string gScene;

}

void pushLog(std::string line)
{
    std::lock_guard<std::mutex> lock(gMutex);
    gLog.push_back(std::move(line));
}

std::vector<std::string> takeLog()
{
    std::lock_guard<std::mutex> lock(gMutex);
    std::vector<std::string> out;
    out.swap(gLog);
    return out;
}

void requestScene(std::string path)
{
    std::lock_guard<std::mutex> lock(gMutex);
    gScene = std::move(path);
}

std::string takeSceneRequest()
{
    std::lock_guard<std::mutex> lock(gMutex);
    std::string out;
    out.swap(gScene);
    return out;
}

}
