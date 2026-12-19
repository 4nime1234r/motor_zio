#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "zio/core/Platform.h"
#include "zio/ui/Fields.h"

namespace zio::ui
{

enum class CodeLanguage
{
    Plain,
    Cpp,
    CSharp,
    Lua,
};

struct SyntaxColors
{
    Color keyword  = rgb(0x6cb6ff);
    Color type     = rgb(0x4ec9b0);
    Color number   = rgb(0xd2a8ff);
    Color string   = rgb(0xe5a06c);
    Color comment  = rgb(0x6a9955);
    Color preproc  = rgb(0xc586c0);
    Color function = rgb(0xdcdcaa);
};

struct Diagnostic
{
    std::string file;
    std::size_t line   = 0;
    std::size_t column = 0;
    bool error         = true;
    std::string message;
    std::string code;
};

ZIO_API CodeLanguage languageForExtension(std::string_view extension);
ZIO_API std::vector<std::vector<TextSpan>> highlightCode(std::string_view text, CodeLanguage language,
                                                         const SyntaxColors& colors = {});
ZIO_API std::optional<Diagnostic> parseDiagnostic(std::string_view line);

}
