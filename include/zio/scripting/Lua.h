#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "zio/core/Platform.h"

namespace zio::scripting
{

struct LuaFrame
{
    std::string function;
    std::filesystem::path file;
    std::size_t line = 0;
};

struct LuaVariable
{
    std::string name;
    std::string value;
    int depth = 0;
};

using LuaInspect  = std::function<void(std::vector<LuaFrame>&, std::vector<LuaVariable>&)>;
using LuaLineHook = std::function<void(const std::filesystem::path& file, std::size_t line, int depth, const LuaInspect& inspect)>;

class ZIO_API LuaRuntime
{
public:
    void setLineHook(LuaLineHook hook);
    static LuaRuntime& instance();

    static std::filesystem::path bundlePath(const std::filesystem::path& projectDir);
    static bool buildScripts(const std::filesystem::path& projectDir, const std::function<void(const std::string&)>& onLine,
                             std::string* error = nullptr);

    bool loadScripts(const std::filesystem::path& bundle, std::string* error = nullptr);
    void unload();
    std::vector<std::string> scriptNames() const;

private:
    LuaRuntime();
    ~LuaRuntime();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
