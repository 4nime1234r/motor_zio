#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace zio_editor
{

enum class ProjectTemplate
{
    Empty,
    BasicScene,
    CSharpScript,
    CppScript
};

const std::vector<std::pair<ProjectTemplate, std::string>>& projectTemplates();

bool applyProjectTemplate(const std::filesystem::path& projectRoot, ProjectTemplate kind, std::string* scene,
                          std::string* error = nullptr);

}
