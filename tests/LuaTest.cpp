#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "zio/scene3d/Scene3D.h"
#include "zio/scripting/DotNet.h"
#include "zio/scripting/Language.h"
#include "zio/scripting/Lua.h"
#include "zio/scripting/Script.h"
#include "zio/ui/Syntax.h"

namespace fs = std::filesystem;
using namespace zio::scripting;

namespace
{

int failures = 0;

void check(bool condition, const std::string& what)
{
    if (!condition)
    {
        std::cerr << "FALLO: " << what << std::endl;
        ++failures;
    }
}

void write(const fs::path& file, const std::string& text)
{
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

bool logged(const std::vector<std::string>& lines, const std::string& text)
{
    for (const std::string& line : lines)
        if (line.find(text) != std::string::npos)
            return true;
    return false;
}

}

int main()
{
    const fs::path project = fs::current_path() / "lua_test";
    std::error_code ec;
    fs::remove_all(project, ec);
    const fs::path scripts = project / "assets" / "scripts";
    fs::create_directories(scripts);

    Languages::registerBuiltin();
    ScriptLanguage* lua = Languages::instance().forExtension("lua");
    check(lua != nullptr, "lenguaje registrado");
    if (!lua)
        return 1;
    write(scripts / "Girar.lua", lua->sourceTemplate("Girar"));
    std::string error;
    std::vector<std::string> output;
    const auto line = [&](const std::string& text) { output.push_back(text); };
    check(lua->build(project, line, &error), "la plantilla compila: " + error);

    write(scripts / "Girar.lua", "local Girar = {}\nfunction Girar:onUpdate(dt)\n    local a = \nreturn Girar\n");
    check(!lua->build(project, line, &error), "detecta el error de sintaxis");
    check(!output.empty(), "informa del error");
    if (!output.empty())
    {
        const auto diagnostic = zio::ui::parseDiagnostic(output.back());
        check(diagnostic && diagnostic->line >= 4 && diagnostic->file.ends_with("Girar.lua"), "linea y archivo: " + output.back());
    }

    write(scripts / "Girar.lua", R"(local Girar = {}
function Girar:onStart()
    self.vueltas = 0
    self.node:setPosition(1, 2, 3)
    local hijo = self.node:create("node", "Hijo")
    print("creado", hijo:name())
end
function Girar:onUpdate(dt)
    self.vueltas = self.vueltas + 1
    self.node:move(dt, 0, 0)
    if self.vueltas == 2 then
        scene.load("assets/scenes/otra.zscene3d")
        log.info("tecla", input.key("Space"), io ~= nil, os.time() > 0, load ~= nil)
        local ayuda = require("Ayuda")
        local a = physics.sphere("dynamic", 0, 5, 0)
        local b = physics.sphere("dynamic", 1, 5, 0)
        local union = physics.joint("distance", a, b, 0, 5, 0)
        physics.destroyJoint(union)
        local canal = audio.createBus("voces")
        audio.busVolume(canal, 0.5)
        log.info("extra", ayuda.doble(4), union > 0, canal == audio.findBus("voces"), pcall(os.exit))
    end
    if self.vueltas == 3 then
        self.node:noExiste()
    end
end
return Girar
)");
    write(scripts / "Ayuda.lua", "return { doble = function(n) return n * 2 end }\n");
    check(lua->build(project, line, &error) && lua->load(project, &error), "compila y carga: " + error);
    check(lua->loadedNames() == std::vector<std::string>({"Ayuda", "Girar"}) || lua->loadedNames() == std::vector<std::string>({"Girar", "Ayuda"}), "nombres de los scripts");

    zio::scene3d::Scene3D scene;
    auto* node = scene.root().addChild<zio::scene3d::Node3D>();
    node->addScript("Girar");
    for (int i = 0; i < 5; ++i)
        scene.update(0.5f);

    check(node->position().x == 2.5f && node->position().y == 2.f, "mueve el nodo: " + std::to_string(node->position().x));
    check(node->children().size() == 1 && node->children().front()->name() == "Hijo", "crea nodos");
    check(DotNetRuntime::takeSceneRequest() == "assets/scenes/otra.zscene3d", "pide cambiar de escena");
    const std::vector<std::string> lines = DotNetRuntime::takeLog();
    for (const std::string& text : lines)
        std::cout << text << std::endl;
    check(logged(lines, "creado\tHijo"), "print");
    check(logged(lines, "extra\t8\t"), "require, articulaciones y canales");
    check(logged(lines, "tecla\tfalse\ttrue\ttrue\ttrue"), "acceso al sistema");
    check(logged(lines, "Girar.lua(24): error LUA en onUpdate de Girar"), "error en ejecucion con archivo y linea");

    scene.root().releaseScripts();
    lua->unload();
    check(!Registry::instance().has("Girar"), "al descargar desaparece");

    fs::remove_all(project, ec);
    return failures == 0 ? 0 : 1;
}
