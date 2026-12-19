#pragma once

#include <filesystem>
#include <optional>
#include <vector>

namespace zio_editor
{

std::filesystem::path recentProjectFile();

std::vector<std::filesystem::path> readRecentProjects(const std::filesystem::path& file);

std::optional<std::filesystem::path> readRecentProject(const std::filesystem::path& file);

bool forgetRecentProject(const std::filesystem::path& file, const std::filesystem::path& projectRoot);

bool writeRecentProject(const std::filesystem::path& file, const std::filesystem::path& projectRoot);

}
