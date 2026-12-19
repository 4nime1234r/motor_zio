#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "core/ScriptErrors.h"
#include "zio/scripting/DotNet.h"
#include "zio/scripting/Language.h"
#include "zio/scripting/NativeScripts.h"

namespace fs = std::filesystem;
using namespace zio_editor;
using namespace zio::scripting;

namespace
{

int failures = 0;

struct Case
{
    std::string name;
    std::string source;
};

void repair(ScriptLanguage& language, const fs::path& project, const Case& broken)
{
    const fs::path file = project / "assets" / "scripts" / ("Girar." + language.newFileExtension());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << broken.source;
    std::string source = broken.source;
    for (int round = 0; round < 3; ++round)
    {
        std::vector<zio::ui::Diagnostic> found;
        std::string error;
        const bool built = language.build(
            project,
            [&](const std::string& line) {
                if (auto diagnostic = zio::ui::parseDiagnostic(line); diagnostic && diagnostic->error)
                    found.push_back(*diagnostic);
            },
            &error);
        if (built)
        {
            std::cout << "[ok]    " << language.displayName() << ": " << broken.name << std::endl;
            return;
        }
        if (found.empty())
        {
            std::cout << "        sin diagnostico: " << error << std::endl;
            break;
        }
        std::cout << "        " << found.front().line << "," << found.front().column << " " << found.front().message << std::endl;
        const auto fix = suggestFix(found.front(), source);
        if (!fix)
            break;
        std::cout << "        -> " << fix->label << std::endl;
        source = fix->text;
        std::ofstream(file, std::ios::binary | std::ios::trunc) << source;
    }
    std::cout << "[FALLO] " << language.displayName() << ": " << broken.name << std::endl;
    ++failures;
}

std::vector<Case> cppCases()
{
    const std::string head = "#include \"zio/scene3d/Node3D.h\"\n#include \"zio/scripting/Script.h\"\n\n";
    const auto script      = [](const std::string& body) {
        return "class Girar : public zio::scripting::Script\n{\npublic:\n    float giro = 0.f;\n    void onUpdate(float dt) override\n"
               "    {\n" +
               body + "    }\n};\n\nZIO_SCRIPT(Girar)\n";
    };
    return {
        {"falta punto y coma", head + script("        giro += dt\n        giro += dt;\n")},
        {"variable mal escrita", head + script("        giro += dt;\n        gird += dt;\n")},
        {"metodo mal escrito", head + script("        node().setPositon({giro, 0.f, 0.f});\n")},
        {"falta include", "#include \"zio/scene3d/Node3D.h\"\n\n" + script("        giro += dt;\n")},
        {"falta include de la biblioteca", head + script("        std::vector<float> v{dt};\n        giro += v[0];\n")},
        {"faltan comillas", head + script("        const char* a = \"hola;\n        giro += dt + a[0];\n")},
        {"falta llave", head + "class Girar : public zio::scripting::Script\n{\npublic:\n    void onUpdate(float dt) override\n    {\n    }\n"},
    };
}

std::vector<Case> sharpCases()
{
    const auto script = [](const std::string& body) {
        return "using Zio;\n\npublic class Girar : Script\n{\n    float giro;\n\n    public override void OnUpdate(float dt)\n    {\n" +
               body + "    }\n}\n";
    };
    return {
        {"falta punto y coma", script("        giro += dt\n")},
        {"variable mal escrita", script("        gird += dt;\n")},
        {"metodo mal escrito", script("        Node.FindChlid(\"a\");\n")},
        {"falta using", "public class Girar : Script\n{\n}\n"},
        {"falta llave", "using Zio;\n\npublic class Girar : Script\n{\n    public override void OnStart()\n    {\n    }\n"},
        {"falta parentesis", script("        Log.Info(\"a\";\n")},
        {"faltan comillas", script("        Log.Info(\"a);\n")},
        {"decimal sin f", script("        giro = 1.5;\n")},
        {"falta using de listas", "using Zio;\n\npublic class Girar : Script\n{\n    List<int> datos;\n}\n"},
        {"sobra llave", "using Zio;\n\npublic class Girar : Script\n{\n}\n}\n"},
    };
}

std::vector<Case> luaCases()
{
    const std::string head = "local Girar = {}\n\n";
    return {
        {"falta end", head + "function Girar:onUpdate(dt)\n    self.a = dt\n\nreturn Girar\n"},
        {"falta end de un if", head + "function Girar:onUpdate(dt)\n    if dt > 0 then\n        self.a = dt\nend\n\nreturn Girar\n"},
        {"falta parentesis", head + "function Girar:onUpdate(dt)\n    print(\"a\", dt\nend\n\nreturn Girar\n"},
        {"falta then", head + "function Girar:onUpdate(dt)\n    if dt > 0\n        self.a = dt\n    end\nend\n\nreturn Girar\n"},
        {"distinto de otro lenguaje", head + "function Girar:onUpdate(dt)\n    if dt != 0 then\n    end\nend\n\nreturn Girar\n"},
        {"sobra end", head + "function Girar:onUpdate(dt)\nend\nend\n\nreturn Girar\n"},
        {"faltan comillas", head + "function Girar:onUpdate(dt)\n    print(\"a)\nend\n\nreturn Girar\n"},
        {"igual en lugar de comparar", head + "function Girar:onUpdate(dt)\n    if dt = 0 then\n    end\nend\n\nreturn Girar\n"},
    };
}

}

int main()
{
    const fs::path project = fs::current_path() / "quickfix_test";
    std::error_code ec;
    fs::remove_all(project, ec);
    fs::create_directories(project / "assets" / "scripts", ec);
    Languages::registerBuiltin();

    for (const std::string extension : {"lua", "cpp", "cs"})
    {
        ScriptLanguage& language = *Languages::instance().forExtension(extension);
        std::string problem;
        if (extension != "lua" && !language.toolsAvailable(&problem))
        {
            std::cout << "[omitida] " << problem << std::endl;
            continue;
        }
        language.prepareProject(project);
        const std::vector<Case> cases = extension == "lua" ? luaCases() : extension == "cpp" ? cppCases() : sharpCases();
        for (const Case& broken : cases)
            repair(language, project, broken);
        for (const auto& entry : fs::directory_iterator(project / "assets" / "scripts", ec))
            fs::remove(entry.path(), ec);
    }

    const auto misspelled = suggestFix({"Girar.lua", 2, 0, true, "LUA en onUpdate de Girar: attempt to call a nil value (method 'setPositon')"},
                                       "local Girar = {}\nfunction Girar:onUpdate(dt) self.node:setPositon(1, 2, 3) end\nreturn Girar\n");
    if (!misspelled || misspelled->text.find("self.node:setPosition(1, 2, 3)") == std::string::npos)
    {
        std::cout << "[FALLO] Lua: metodo mal escrito en ejecucion" << std::endl;
        ++failures;
    }

    return failures == 0 ? 0 : 1;
}
