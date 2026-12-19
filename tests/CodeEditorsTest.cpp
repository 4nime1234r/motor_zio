#include <filesystem>
#include <fstream>
#include <iostream>

#include "core/CodeEditors.h"

namespace fs = std::filesystem;
using namespace zio_editor;

namespace
{

int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition)
    {
        std::cerr << "FALLO: " << what << std::endl;
        ++failures;
    }
}

}

int main()
{
    const fs::path folder = fs::current_path() / "editor con espacios";
    fs::create_directories(folder);
#if defined(_WIN32)
    const fs::path program = folder / "miedit.exe";
    std::ofstream(program) << "x";
    const fs::path file = folder / "Girar.lua";

    const auto quoted = codeEditorLaunch("\"" + program.string() + "\" -n{linea} \"{archivo}\"", file, 12, folder);
    check(quoted && quoted->program == program.wstring(), "programa entre comillas");
    check(quoted && quoted->arguments == L"-n12 \"" + file.wstring() + L"\"", "linea y archivo");

    const auto plain = codeEditorLaunch(program.string(), file, 0, folder);
    check(plain && plain->program == program.wstring(), "ruta con espacios sin comillas");
    check(plain && plain->arguments == L"\"" + file.wstring() + L"\"", "anade el archivo");

    const auto byName = codeEditorLaunch("notepad", file, 3, folder);
    check(byName && fs::path(byName->program).filename() == "notepad.exe", "por nombre");

    const auto project = codeEditorLaunch("notepad \"{carpeta}\" -g \"{archivo}:{linea}\"", file, 5, folder);
    check(project && project->arguments == L"\"" + folder.wstring() + L"\" -g \"" + file.wstring() + L":5\"", "carpeta");

    check(!codeEditorLaunch("programa_que_no_existe_zio", file, 1, folder), "programa inexistente");
    check(!codeEditorLaunch("   ", file, 1, folder), "vacio");

    bool notepad = false;
    for (const CodeEditor& editor : installedCodeEditors())
    {
        std::cout << editor.name << ": " << editor.command << std::endl;
        notepad = notepad || editor.name == "Bloc de notas";
    }
    check(notepad, "detecta el bloc de notas");

#else
    const fs::path program = folder / "miedit";
    std::ofstream(program) << "x";
    const fs::path file = folder / "Girar.lua";

    const auto quoted = codeEditorLaunch("\"" + program.string() + "\" -n{linea} \"{archivo}\"", file, 12, folder);
    check(quoted && quoted->program == program.string(), "programa entre comillas");
    check(quoted && quoted->arguments == "-n12 \"" + file.string() + "\"", "linea y archivo");

    const auto plain = codeEditorLaunch(program.string(), file, 0, folder);
    check(plain && plain->program == program.string(), "ruta con espacios sin comillas");
    check(plain && plain->arguments == "\"" + file.string() + "\"", "anade el archivo");

    const auto byName = codeEditorLaunch("true", file, 3, folder);
    check(byName && fs::path(byName->program).filename() == "true", "por nombre");

    const auto project = codeEditorLaunch("true \"{carpeta}\" -g \"{archivo}:{linea}\"", file, 5, folder);
    check(project && project->arguments == "\"" + folder.string() + "\" -g \"" + file.string() + ":5\"", "carpeta");

    check(!codeEditorLaunch("programa_que_no_existe_zio", file, 1, folder), "programa inexistente");
    check(!codeEditorLaunch("   ", file, 1, folder), "vacio");
    check(openInExternalEditor("true", file, 1, folder), "lanza el programa");

    for (const CodeEditor& editor : installedCodeEditors())
        std::cout << editor.name << ": " << editor.command << std::endl;

#endif

    std::error_code ec;
    fs::remove_all(folder, ec);
    return failures == 0 ? 0 : 1;
}
