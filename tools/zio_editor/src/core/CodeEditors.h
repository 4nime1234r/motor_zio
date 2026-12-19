#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace zio_editor
{

struct CodeEditor
{
    std::string name;
    std::string command;
};

struct EditorLaunch
{
    std::wstring program;
    std::wstring arguments;
};

std::vector<CodeEditor> installedCodeEditors();
std::optional<EditorLaunch> codeEditorLaunch(const std::string& command, const std::filesystem::path& file, std::size_t line,
                                             const std::filesystem::path& folder);
bool openInExternalEditor(const std::string& command, const std::filesystem::path& file, std::size_t line,
                          const std::filesystem::path& folder);

}
