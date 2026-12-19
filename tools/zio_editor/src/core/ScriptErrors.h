#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "zio/ui/Syntax.h"

namespace zio_editor
{

struct ErrorReport
{
    std::string what;
    std::string origin;
};

struct QuickFix
{
    std::string label;
    std::string text;
};

ErrorReport describeError(const zio::ui::Diagnostic& diagnostic);
std::optional<QuickFix> suggestFix(const zio::ui::Diagnostic& diagnostic, const std::string& source);

}
