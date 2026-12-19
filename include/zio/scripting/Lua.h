#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "zio/core/Platform.h"

namespace zio::scripting
{

class ZIO_API LuaRuntime
{
public:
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
