#include <filesystem>
#include <iostream>
#include <string>

#include "core/ProjectTemplates.h"
#include "core/RecentProject.h"
#include "project/ProjectManager.h"
#include "zio/scene3d/Scene3D.h"
#include "zio/scene3d/SceneIO3D.h"

namespace fs = std::filesystem;

namespace
{

int failures = 0;

void check(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::cerr << "FALLO: " << what << "\n";
    ++failures;
}

}

int main()
{
    using namespace zio_editor;
    const fs::path base = fs::current_path() / "template_test";
    fs::remove_all(base);
    fs::create_directories(base);

    int index = 0;
    for (const auto& [kind, title] : projectTemplates())
    {
        ProjectManager project;
        std::string error;
        const std::string name = "p" + std::to_string(index++);
        check(project.createProject(base, name, &error), title + ": " + error);
        std::string scene;
        check(applyProjectTemplate(project.rootDir(), kind, &scene, &error), title + ": " + error);
        check(scene.empty() == (kind == ProjectTemplate::Empty), title + ": escena");
        if (!scene.empty())
        {
            zio::scene3d::Scene3D loaded;
            check(zio::scene3d::loadScene3DFile(loaded, (project.rootDir() / scene).string(), &error), title + ": " + error);
            check(loaded.root().children().size() == 3, title + ": nodos");
        }
    }

    const fs::path list = base / "recientes.txt";
    check(writeRecentProject(list, base / "p0"), "primer reciente");
    check(writeRecentProject(list, base / "p1"), "segundo reciente");
    check(writeRecentProject(list, base / "p0"), "repetido");
    const auto recents = readRecentProjects(list);
    check(recents.size() == 2 && recents.front() == base / "p0", "orden de recientes");

    fs::remove_all(base);
    return failures == 0 ? 0 : 1;
}
