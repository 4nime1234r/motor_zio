#include "core/RecentProject.h"

#include "core/Host.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace zio_editor
{

fs::path recentProjectFile()
{
    const fs::path config = configRoot();
    return config.empty() ? fs::path() : config / "ZioEditor" / "ultimo_proyecto.txt";
}

std::vector<fs::path> readRecentProjects(const fs::path& file)
{
    std::vector<fs::path> projects;
    if (file.empty())
        return projects;

    std::ifstream in(file, std::ios::binary);
    std::string line;
    bool first = true;
    while (std::getline(in, line))
    {
        if (first && line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF)
            line.erase(0, 3);
        first = false;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.erase(0, 1);
        if (line.empty())
            continue;

        const fs::path project(line);
        std::error_code ec;
        if (fs::is_directory(project, ec) && std::find(projects.begin(), projects.end(), project) == projects.end())
            projects.push_back(project);
    }
    return projects;
}

std::optional<fs::path> readRecentProject(const fs::path& file)
{
    const std::vector<fs::path> projects = readRecentProjects(file);
    if (projects.empty())
        return std::nullopt;
    return projects.front();
}

namespace
{

bool storeProjects(const fs::path& file, const std::vector<fs::path>& projects)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (ec)
        return false;

    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    for (const fs::path& project : projects)
        out << project.string() << "\n";
    return static_cast<bool>(out);
}

}

bool forgetRecentProject(const fs::path& file, const fs::path& projectRoot)
{
    if (file.empty() || projectRoot.empty())
        return false;
    std::vector<fs::path> projects = readRecentProjects(file);
    projects.erase(std::remove(projects.begin(), projects.end(), projectRoot), projects.end());
    return storeProjects(file, projects);
}

bool writeRecentProject(const fs::path& file, const fs::path& projectRoot)
{
    if (file.empty() || projectRoot.empty())
        return false;

    std::vector<fs::path> projects = readRecentProjects(file);
    projects.erase(std::remove(projects.begin(), projects.end(), projectRoot), projects.end());
    projects.insert(projects.begin(), projectRoot);

    return storeProjects(file, projects);
}

}
