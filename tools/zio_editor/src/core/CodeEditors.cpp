#include "core/CodeEditors.h"

#if defined(_WIN32)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shellapi.h>

#include <algorithm>
#include <cstdlib>

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

struct Known
{
    const char* name;
    std::vector<const wchar_t*> programs;
    std::vector<const wchar_t*> places;
    const char* arguments;
};

const std::vector<Known>& known()
{
    static const std::vector<Known> editors = {
        {"Visual Studio Code", {L"code.cmd"}, {L"%LOCALAPPDATA%\\Programs\\Microsoft VS Code\\Code.exe",
                                               L"%ProgramFiles%\\Microsoft VS Code\\Code.exe"},
         "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Cursor", {L"cursor.cmd"}, {L"%LOCALAPPDATA%\\Programs\\cursor\\Cursor.exe"}, "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"VSCodium", {L"codium.cmd"}, {L"%LOCALAPPDATA%\\Programs\\VSCodium\\VSCodium.exe"},
         "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Windsurf", {L"windsurf.cmd"}, {L"%LOCALAPPDATA%\\Programs\\Windsurf\\Windsurf.exe"},
         "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Visual Studio", {L"devenv.exe"},
         {L"%ProgramFiles%\\Microsoft Visual Studio\\2022\\Community\\Common7\\IDE\\devenv.exe",
          L"%ProgramFiles%\\Microsoft Visual Studio\\2022\\Professional\\Common7\\IDE\\devenv.exe",
          L"%ProgramFiles%\\Microsoft Visual Studio\\2022\\Enterprise\\Common7\\IDE\\devenv.exe"},
         "/edit \"{archivo}\""},
        {"Rider", {L"rider64.exe", L"rider.cmd"}, {}, "--line {linea} \"{archivo}\""},
        {"Notepad++", {L"notepad++.exe"}, {L"%ProgramFiles%\\Notepad++\\notepad++.exe",
                                           L"%ProgramFiles(x86)%\\Notepad++\\notepad++.exe"},
         "-n{linea} \"{archivo}\""},
        {"Sublime Text", {L"subl.exe"}, {L"%ProgramFiles%\\Sublime Text\\subl.exe"}, "\"{archivo}:{linea}\""},
        {"Zed", {L"zed.exe"}, {L"%LOCALAPPDATA%\\Programs\\Zed\\Zed.exe"}, "\"{archivo}:{linea}\""},
        {"gVim", {L"gvim.exe"}, {}, "+{linea} \"{archivo}\""},
        {"Neovim", {L"nvim.exe"}, {}, "+{linea} \"{archivo}\""},
        {"Bloc de notas", {L"notepad.exe"}, {}, "\"{archivo}\""},
    };
    return editors;
}

std::string utf8(const std::wstring& text)
{
    const std::u8string out = fs::path(text).u8string();
    return std::string(out.begin(), out.end());
}

std::wstring wide(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())).wstring(); }

std::wstring onPath(const std::wstring& name)
{
    wchar_t found[MAX_PATH * 4];
    const bool hasExtension = fs::path(name).has_extension();
    for (const wchar_t* extension : {L".exe", L".cmd", L".bat"})
    {
        const DWORD length = SearchPathW(nullptr, name.c_str(), hasExtension ? nullptr : extension, MAX_PATH * 4, found, nullptr);
        if (length > 0 && length < MAX_PATH * 4)
            return found;
        if (hasExtension)
            break;
    }
    return {};
}

std::wstring expanded(const wchar_t* place)
{
    wchar_t out[MAX_PATH * 4];
    const DWORD length = ExpandEnvironmentStringsW(place, out, MAX_PATH * 4);
    return length > 0 && length < MAX_PATH * 4 ? std::wstring(out) : std::wstring();
}

void replaceAll(std::wstring& text, const std::wstring& from, const std::wstring& to)
{
    for (std::size_t at = text.find(from); at != std::wstring::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}

}

std::vector<CodeEditor> installedCodeEditors()
{
    std::vector<CodeEditor> out;
    std::error_code ec;
    for (const Known& editor : known())
    {
        std::wstring program;
        for (const wchar_t* name : editor.programs)
            if (program.empty())
                program = onPath(name);
        for (const wchar_t* place : editor.places)
            if (program.empty() && fs::is_regular_file(expanded(place), ec))
                program = expanded(place);
        if (!program.empty())
            out.push_back({editor.name, "\"" + utf8(program) + "\" " + editor.arguments});
    }
    return out;
}

std::optional<EditorLaunch> codeEditorLaunch(const std::string& command, const fs::path& file, std::size_t line,
                                             const fs::path& folder)
{
    std::wstring text = wide(command);
    const std::size_t first = text.find_first_not_of(L" \t");
    if (first == std::wstring::npos)
        return std::nullopt;
    text.erase(0, first);
    text.erase(text.find_last_not_of(L" \t\r\n") + 1);

    std::error_code ec;
    std::wstring program;
    std::wstring arguments;
    if (text.front() == L'"')
    {
        const std::size_t close = text.find(L'"', 1);
        if (close == std::wstring::npos)
            return std::nullopt;
        program   = text.substr(1, close - 1);
        arguments = text.substr(close + 1);
    }
    else if (fs::is_regular_file(text, ec))
        program = text;
    else
    {
        const std::size_t space = text.find(L' ');
        program                 = text.substr(0, space);
        arguments               = space == std::wstring::npos ? std::wstring() : text.substr(space);
    }
    if (program.empty())
        return std::nullopt;
    if (!fs::is_regular_file(program, ec))
    {
        const std::wstring found = onPath(program);
        if (found.empty())
            return std::nullopt;
        program = found;
    }
    arguments.erase(0, arguments.find_first_not_of(L' '));

    if (arguments.find(L"{archivo}") == std::wstring::npos)
        arguments += std::wstring(arguments.empty() ? L"" : L" ") + L"\"{archivo}\"";
    replaceAll(arguments, L"{linea}", std::to_wstring(line ? line : 1));
    replaceAll(arguments, L"{carpeta}", folder.empty() ? file.parent_path().wstring() : folder.wstring());
    replaceAll(arguments, L"{archivo}", file.wstring());
    return EditorLaunch{program, arguments};
}

bool openInExternalEditor(const std::string& command, const fs::path& file, std::size_t line, const fs::path& folder)
{
    auto launch = codeEditorLaunch(command, file, line, folder);
    if (!launch)
        return false;
    std::wstring extension = fs::path(launch->program).extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(), ::towlower);
    int show = SW_SHOWNORMAL;
    if (extension == L".cmd" || extension == L".bat")
    {
        launch->arguments = L"/s /c \"\"" + launch->program + L"\" " + launch->arguments + L"\"";
        launch->program   = L"cmd.exe";
        show              = SW_HIDE;
    }
    const HINSTANCE result =
        ShellExecuteW(nullptr, L"open", launch->program.c_str(), launch->arguments.c_str(), nullptr, show);
    return reinterpret_cast<INT_PTR>(result) > 32;
}

}

#else

#include "internal/Process.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

struct Known
{
    const char* name;
    std::vector<const char*> programs;
    const char* arguments;
};

const std::vector<Known>& known()
{
    static const std::vector<Known> editors = {
        {"Visual Studio Code", {"code"}, "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Cursor", {"cursor"}, "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"VSCodium", {"codium"}, "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Windsurf", {"windsurf"}, "\"{carpeta}\" -g \"{archivo}:{linea}\""},
        {"Rider", {"rider"}, "--line {linea} \"{archivo}\""},
        {"Sublime Text", {"subl"}, "\"{archivo}:{linea}\""},
        {"Zed", {"zed", "zeditor"}, "\"{archivo}:{linea}\""},
        {"Kate", {"kate"}, "-l {linea} \"{archivo}\""},
        {"Geany", {"geany"}, "--line={linea} \"{archivo}\""},
        {"Editor de texto de GNOME", {"gnome-text-editor"}, "\"{archivo}\""},
        {"gedit", {"gedit"}, "+{linea} \"{archivo}\""},
        {"Mousepad", {"mousepad"}, "--line={linea} \"{archivo}\""},
        {"Xed", {"xed"}, "+{linea} \"{archivo}\""},
        {"gVim", {"gvim"}, "+{linea} \"{archivo}\""},
    };
    return editors;
}

void replaceAll(std::string& text, const std::string& from, const std::string& to)
{
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}

std::vector<std::string> split(const std::string& text)
{
    std::vector<std::string> out;
    std::string current;
    bool quoted  = false;
    bool present = false;
    for (const char c : text)
    {
        if (c == '"')
        {
            quoted  = !quoted;
            present = true;
        }
        else if (!quoted && (c == ' ' || c == '\t'))
        {
            if (present)
                out.push_back(current);
            current.clear();
            present = false;
        }
        else
        {
            current += c;
            present = true;
        }
    }
    if (present)
        out.push_back(current);
    return out;
}

}

std::vector<CodeEditor> installedCodeEditors()
{
    std::vector<CodeEditor> out;
    for (const Known& editor : known())
        for (const char* name : editor.programs)
            if (const fs::path program = zio::process::findInPath(name); !program.empty())
            {
                out.push_back({editor.name, "\"" + program.string() + "\" " + editor.arguments});
                break;
            }
    return out;
}

std::optional<EditorLaunch> codeEditorLaunch(const std::string& command, const fs::path& file, std::size_t line,
                                             const fs::path& folder)
{
    std::string text        = command;
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos)
        return std::nullopt;
    text.erase(0, first);
    text.erase(text.find_last_not_of(" \t\r\n") + 1);

    std::error_code ec;
    std::string program;
    std::string arguments;
    if (text.front() == '"')
    {
        const std::size_t close = text.find('"', 1);
        if (close == std::string::npos)
            return std::nullopt;
        program   = text.substr(1, close - 1);
        arguments = text.substr(close + 1);
    }
    else if (fs::is_regular_file(text, ec))
        program = text;
    else
    {
        const std::size_t space = text.find(' ');
        program                 = text.substr(0, space);
        arguments               = space == std::string::npos ? std::string() : text.substr(space);
    }
    if (program.empty())
        return std::nullopt;
    if (!fs::is_regular_file(program, ec))
    {
        const fs::path found = zio::process::findInPath(program);
        if (found.empty())
            return std::nullopt;
        program = found.string();
    }
    arguments.erase(0, arguments.find_first_not_of(' '));

    if (arguments.find("{archivo}") == std::string::npos)
        arguments += std::string(arguments.empty() ? "" : " ") + "\"{archivo}\"";
    replaceAll(arguments, "{linea}", std::to_string(line ? line : 1));
    replaceAll(arguments, "{carpeta}", folder.empty() ? file.parent_path().string() : folder.string());
    replaceAll(arguments, "{archivo}", file.string());
    return EditorLaunch{program, arguments};
}

bool openInExternalEditor(const std::string& command, const fs::path& file, std::size_t line, const fs::path& folder)
{
    const auto launch = codeEditorLaunch(command, file, line, folder);
    if (!launch)
        return false;
    std::vector<std::string> arguments = split(launch->arguments);
    arguments.insert(arguments.begin(), launch->program);
    return zio::process::launch(arguments);
}

}

#endif
