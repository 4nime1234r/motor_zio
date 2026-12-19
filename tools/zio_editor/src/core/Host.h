#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shellapi.h>
#else
#include "internal/Process.h"
#endif

namespace zio_editor
{

#if defined(_WIN32)
inline constexpr const char* kExecutableSuffix = ".exe";
#else
inline constexpr const char* kExecutableSuffix = "";
#endif

inline std::filesystem::path selfExecutable()
{
#if defined(_WIN32)
    wchar_t buffer[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH * 4);
    return length == 0 || length >= MAX_PATH * 4 ? std::filesystem::path() : std::filesystem::path(buffer);
#else
    return zio::process::selfPath();
#endif
}

inline std::filesystem::path configRoot()
{
    if (const char* appData = std::getenv("APPDATA"); appData && *appData)
        return appData;
#if !defined(_WIN32)
    if (const char* config = std::getenv("XDG_CONFIG_HOME"); config && *config)
        return config;
    if (const char* home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".config";
#endif
    return {};
}

inline bool openWithSystem(const std::filesystem::path& path)
{
#if defined(_WIN32)
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    return zio::process::launch({"xdg-open", path.string()});
#endif
}

inline bool startProgram(const std::filesystem::path& program, const std::vector<std::filesystem::path>& arguments,
                         const std::filesystem::path& directory)
{
#if defined(_WIN32)
    std::wstring line;
    for (const std::filesystem::path& argument : arguments)
        line += L"\"" + argument.wstring() + L"\" ";
    const HINSTANCE result =
        ShellExecuteW(nullptr, L"open", program.c_str(), line.c_str(), directory.c_str(), SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    std::vector<std::string> command = {program.string()};
    for (const std::filesystem::path& argument : arguments)
        command.push_back(argument.string());
    return zio::process::launch(command, directory);
#endif
}

}
