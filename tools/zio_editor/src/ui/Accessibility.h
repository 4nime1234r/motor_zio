#pragma once

#include <filesystem>
#include <map>
#include <string>

#include "zio/ui/UI.h"

namespace zio_editor
{

struct AccessibilityOptions
{
    std::string language = "es";
    bool highContrast    = false;
    bool narrator        = false;
    int textPercent      = 100;
};

AccessibilityOptions readAccessibility(const std::filesystem::path& file);
bool writeAccessibility(const std::filesystem::path& file, const AccessibilityOptions& options);
std::map<std::string, std::string> translationsFor(const std::string& language);
void applyContrast(zio::ui::Theme& theme, bool high);

}
