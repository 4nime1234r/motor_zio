#include "core/ProjectTemplates.h"

#include <fstream>
#include <memory>
#include <system_error>

#include "zio/scene3d/Scene3D.h"
#include "zio/scene3d/SceneIO3D.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

constexpr const char* kSceneRelative = "assets/scenes/principal.zscene3d";

constexpr const char* kCSharpSource = R"(using System.Numerics;
using Zio;

public class Girar : Script
{
    public override void OnUpdate(float dt)
    {
        Node.Rotation = Quaternion.CreateFromAxisAngle(Vector3.UnitY, dt) * Node.Rotation;
    }
}
)";

constexpr const char* kCppSource = R"(#include "zio/scene3d/Node3D.h"
#include "zio/scripting/Script.h"

class Girar : public zio::scripting::Script
{
public:
    void onUpdate(float dt) override
    {
        node().setRotation(zio::math::Quaternion::fromAxisAngle({0.f, 1.f, 0.f}, dt) * node().rotation());
    }
};

ZIO_SCRIPT(Girar)
)";

bool writeText(const fs::path& file, const char* text, std::string* error)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
    if (out)
        return true;
    if (error)
        *error = "No se pudo escribir " + file.string();
    return false;
}

bool addCube(zio::scene3d::Node3D& parent, const char* name, zio::math::Vec3 position, zio::math::Vec3 scale,
             zio::renderer::Color color, const char* script, std::string* error)
{
    auto cube = std::make_unique<zio::scene3d::MeshNode>();
    if (!cube->setMeshSource("cube", error))
        return false;
    cube->setName(name);
    cube->setPosition(position);
    cube->setScale(scale);
    cube->setColor(color);
    if (script)
        cube->addScript(script);
    parent.addChild(std::move(cube));
    return true;
}

}

const std::vector<std::pair<ProjectTemplate, std::string>>& projectTemplates()
{
    static const std::vector<std::pair<ProjectTemplate, std::string>> list = {
        {ProjectTemplate::Empty, "Vacío"},
        {ProjectTemplate::BasicScene, "Escena básica"},
        {ProjectTemplate::CSharpScript, "Escena con script de C#"},
        {ProjectTemplate::CppScript, "Escena con script de C++"}};
    return list;
}

bool applyProjectTemplate(const fs::path& projectRoot, ProjectTemplate kind, std::string* scene, std::string* error)
{
    if (scene)
        scene->clear();
    if (kind == ProjectTemplate::Empty)
        return true;

    const char* script = nullptr;
    if (kind == ProjectTemplate::CSharpScript)
    {
        script = "Girar";
        if (!writeText(projectRoot / "assets" / "scripts" / "Girar.cs", kCSharpSource, error))
            return false;
    }
    else if (kind == ProjectTemplate::CppScript)
    {
        script = "Girar";
        if (!writeText(projectRoot / "assets" / "scripts" / "Girar.cpp", kCppSource, error))
            return false;
    }

    zio::scene3d::Scene3D built;
    built.camera().position = {4.f, 3.f, 6.f};
    built.camera().target   = {0.f, 0.5f, 0.f};
    if (!addCube(built.root(), "Suelo", {0.f, -0.1f, 0.f}, {8.f, 0.2f, 8.f}, {0.55f, 0.57f, 0.6f, 1.f}, nullptr, error))
        return false;
    if (!addCube(built.root(), "Cubo", {0.f, 0.5f, 0.f}, {1.f, 1.f, 1.f}, {0.9f, 0.55f, 0.2f, 1.f}, script, error))
        return false;
    auto light = std::make_unique<zio::scene3d::LightNode>();
    light->setName("Luz puntual");
    light->setPosition({2.f, 3.f, 2.f});
    built.root().addChild(std::move(light));

    const fs::path file = projectRoot / kSceneRelative;
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (!zio::scene3d::saveScene3DFile(built, file.string(), error))
        return false;
    if (scene)
        *scene = kSceneRelative;
    return true;
}

}
