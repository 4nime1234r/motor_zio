#include "zio/ui/Syntax.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace zio::ui
{

namespace
{

const std::set<std::string_view>& keywords(CodeLanguage language)
{
    static const std::set<std::string_view> cpp = {
        "alignas",   "auto",     "break",     "case",      "catch",    "class",    "const",     "constexpr", "consteval",
        "continue",  "decltype", "default",   "delete",    "do",       "else",     "enum",      "explicit",  "extern",
        "false",     "final",    "for",       "friend",    "goto",     "if",       "inline",    "mutable",   "namespace",
        "new",       "noexcept", "nullptr",   "operator",  "override", "private",  "protected", "public",    "return",
        "sizeof",    "static",   "struct",    "switch",    "template", "this",     "throw",     "true",      "try",
        "typedef",   "typename", "union",     "using",     "virtual",  "volatile", "while",     "co_await",  "co_return",
        "co_yield",  "requires", "concept",   "static_cast", "dynamic_cast", "const_cast", "reinterpret_cast"};
    static const std::set<std::string_view> csharp = {
        "abstract", "as",       "async",    "await",     "base",      "break",    "case",     "catch",    "class",
        "const",    "continue", "default",  "delegate",  "do",        "else",     "enum",     "event",    "explicit",
        "extern",   "false",    "finally",  "for",       "foreach",   "get",      "goto",     "if",       "implicit",
        "in",       "interface", "internal", "is",       "lock",      "namespace", "new",     "null",     "operator",
        "out",      "override", "params",   "partial",   "private",   "protected", "public",  "readonly", "record",
        "ref",      "return",   "sealed",   "set",       "sizeof",    "static",   "struct",   "switch",   "this",
        "throw",    "true",     "try",      "typeof",    "unsafe",    "using",    "var",      "virtual",  "volatile",
        "while",    "yield"};
    static const std::set<std::string_view> lua = {"and",   "break", "do",     "else", "elseif", "end",   "false",
                                                   "for",   "function", "goto", "if",  "in",     "local", "nil",
                                                   "not",   "or",    "repeat", "return", "self", "then",  "true",
                                                   "until", "while"};
    static const std::set<std::string_view> none;
    return language == CodeLanguage::Cpp      ? cpp
           : language == CodeLanguage::CSharp ? csharp
           : language == CodeLanguage::Lua    ? lua
                                              : none;
}

bool isType(std::string_view word)
{
    static const std::set<std::string_view> builtin = {"void",   "bool",   "char",  "short", "int",    "long",
                                                       "float",  "double", "byte",  "uint",  "string", "object",
                                                       "size_t", "signed", "unsigned", "decimal", "wchar_t"};
    return builtin.count(word) > 0 || (word.size() > 1 && std::isupper(static_cast<unsigned char>(word.front())) &&
                                       std::any_of(word.begin(), word.end(), [](unsigned char c) { return std::islower(c); }));
}

bool wordChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || static_cast<unsigned char>(c) >= 0x80; }

bool parseNumber(std::string_view text, std::size_t& value)
{
    if (text.empty() || text.size() > 7)
        return false;
    value = 0;
    for (const char c : text)
    {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + static_cast<std::size_t>(c - '0');
    }
    return true;
}

void plainQuotes(std::string& text)
{
    for (const char* curly : {"\xe2\x80\x98", "\xe2\x80\x99"})
        for (std::size_t at = text.find(curly); at != std::string::npos; at = text.find(curly, at))
            text.replace(at, 3, "'");
}

std::string firstQuoted(const std::string& text, std::size_t from)
{
    const std::size_t open = text.find('\'', from);
    const std::size_t close = open == std::string::npos ? open : text.find('\'', open + 1);
    return close == std::string::npos ? std::string() : text.substr(open + 1, close - open - 1);
}

void classifyGnu(Diagnostic& diagnostic)
{
    std::string& message = diagnostic.message;
    const auto has       = [&](const char* text) { return message.find(text) != std::string::npos; };
    if (has("expected ';'"))
        diagnostic.code = "C2143";
    else if (has("was not declared in this scope") || has("use of undeclared identifier") || has("does not name a") ||
             has("unknown type name"))
        diagnostic.code = "C2065";
    else if (has("has no member named") || has("is not a member of") || has("no member named"))
    {
        diagnostic.code = "C2039";
        const std::size_t after = message.find("member named");
        if (after != std::string::npos)
            if (const std::string member = firstQuoted(message, after); !member.empty())
                message = "'" + member + "': " + message;
    }
    else if (has("No such file or directory") || has("file not found"))
        diagnostic.code = "C1083";
    else if (has("expected '}'"))
        diagnostic.code = "C1075";
    else if (has("expected class-name"))
        diagnostic.code = "C2504";
    else if (has("missing terminating"))
        diagnostic.code = "C2001";
    else if (has("cannot convert") || has("invalid conversion") || has("no viable conversion"))
        diagnostic.code = "C2440";
}

std::optional<Diagnostic> parseGnu(std::string_view line)
{
    for (const auto& [marker, isError] : {std::pair<std::string_view, bool>{": error: ", true},
                                          {": fatal error: ", true},
                                          {": warning: ", false}})
    {
        const std::size_t at = line.find(marker);
        if (at == std::string_view::npos)
            continue;
        std::string_view position = line.substr(0, at);
        Diagnostic diagnostic;
        const std::size_t last = position.rfind(':');
        if (last == std::string_view::npos || !parseNumber(position.substr(last + 1), diagnostic.column))
            continue;
        position               = position.substr(0, last);
        const std::size_t prev = position.rfind(':');
        if (prev == std::string_view::npos || prev == 0 || !parseNumber(position.substr(prev + 1), diagnostic.line))
            continue;
        diagnostic.file    = std::string(position.substr(0, prev));
        diagnostic.error   = isError;
        diagnostic.message = std::string(line.substr(at + marker.size()));
        plainQuotes(diagnostic.message);
        classifyGnu(diagnostic);
        return diagnostic;
    }
    return std::nullopt;
}

}

CodeLanguage languageForExtension(std::string_view extension)
{
    std::string ext(extension);
    if (!ext.empty() && ext.front() == '.')
        ext.erase(0, 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == "cpp" || ext == "cc" || ext == "h" || ext == "hpp" || ext == "c")
        return CodeLanguage::Cpp;
    if (ext == "cs")
        return CodeLanguage::CSharp;
    if (ext == "lua")
        return CodeLanguage::Lua;
    return CodeLanguage::Plain;
}

std::vector<std::vector<TextSpan>> highlightCode(std::string_view text, CodeLanguage language, const SyntaxColors& colors)
{
    std::vector<std::vector<TextSpan>> lines(1);
    if (language == CodeLanguage::Plain)
    {
        lines.resize(static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n')) + 1);
        return lines;
    }

    std::size_t lineStart = 0;
    bool blockComment     = false;
    std::size_t i         = 0;
    const auto paint      = [&](std::size_t from, std::size_t to, Color color) {
        if (to > from)
            lines.back().push_back({from - lineStart, to - lineStart, color});
    };

    while (i < text.size())
    {
        const char c = text[i];
        if (c == '\n')
        {
            lines.emplace_back();
            lineStart = ++i;
            continue;
        }
        if (language == CodeLanguage::Lua &&
            (blockComment || (c == '-' && i + 1 < text.size() && text[i + 1] == '-')))
        {
            const std::size_t from = i;
            if (!blockComment && text.substr(i).starts_with("--[["))
                blockComment = true;
            while (i < text.size() && text[i] != '\n')
            {
                if (blockComment && text.substr(i).starts_with("]]"))
                {
                    i += 2;
                    blockComment = false;
                    break;
                }
                ++i;
            }
            paint(from, i, colors.comment);
            continue;
        }
        const bool slashes = language != CodeLanguage::Lua;
        if (slashes && (blockComment || (c == '/' && i + 1 < text.size() && text[i + 1] == '*')))
        {
            const std::size_t from = i;
            if (!blockComment)
                i += 2;
            blockComment = true;
            while (i < text.size() && text[i] != '\n')
            {
                if (text[i] == '*' && i + 1 < text.size() && text[i + 1] == '/')
                {
                    i += 2;
                    blockComment = false;
                    break;
                }
                ++i;
            }
            paint(from, i, colors.comment);
            continue;
        }
        if (slashes && c == '/' && i + 1 < text.size() && text[i + 1] == '/')
        {
            const std::size_t from = i;
            while (i < text.size() && text[i] != '\n')
                ++i;
            paint(from, i, colors.comment);
            continue;
        }
        if (slashes && c == '#' && text.substr(lineStart, i - lineStart).find_first_not_of(" \t") == std::string_view::npos)
        {
            const std::size_t from = i++;
            while (i < text.size() && wordChar(text[i]))
                ++i;
            paint(from, i, colors.preproc);
            continue;
        }
        if (c == '"' || c == '\'')
        {
            const std::size_t from = i++;
            while (i < text.size() && text[i] != '\n' && text[i] != c)
                i += (text[i] == '\\' && i + 1 < text.size() && text[i + 1] != '\n') ? 2 : 1;
            if (i < text.size() && text[i] == c)
                ++i;
            paint(from, i, colors.string);
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c)))
        {
            const std::size_t from = i;
            while (i < text.size() && (wordChar(text[i]) || text[i] == '.'))
                ++i;
            paint(from, i, colors.number);
            continue;
        }
        if (wordChar(c))
        {
            const std::size_t from = i;
            while (i < text.size() && wordChar(text[i]))
                ++i;
            const std::string_view word = text.substr(from, i - from);
            std::size_t next            = i;
            while (next < text.size() && text[next] == ' ')
                ++next;
            if (keywords(language).count(word))
                paint(from, i, colors.keyword);
            else if (slashes && isType(word) && !(next < text.size() && text[next] == '('))
                paint(from, i, colors.type);
            else if (next < text.size() && text[next] == '(')
                paint(from, i, colors.function);
            continue;
        }
        ++i;
    }
    return lines;
}

std::optional<Diagnostic> parseDiagnostic(std::string_view line)
{
    for (const auto& [marker, isError] : {std::pair<std::string_view, bool>{"): error ", true},
                                          {"): fatal error ", true},
                                          {"): warning ", false}})
    {
        const std::size_t at = line.find(marker);
        if (at == std::string_view::npos)
            continue;
        const std::size_t open = line.rfind('(', at);
        if (open == std::string_view::npos || open == 0)
            continue;
        const std::string_view position = line.substr(open + 1, at - open - 1);
        const std::size_t comma         = position.find(',');
        Diagnostic diagnostic;
        if (!parseNumber(position.substr(0, comma), diagnostic.line))
            continue;
        if (comma != std::string_view::npos)
        {
            const std::string_view rest = position.substr(comma + 1);
            parseNumber(rest.substr(0, rest.find(',')), diagnostic.column);
        }
        std::string_view file = line.substr(0, open);
        while (!file.empty() && (file.front() == ' ' || file.front() == '\t'))
            file.remove_prefix(1);
        std::string_view message = line.substr(at + marker.size());
        const std::size_t project = message.rfind(" [");
        if (project != std::string_view::npos && message.ends_with("]"))
            message = message.substr(0, project);
        diagnostic.file    = std::string(file);
        diagnostic.error   = isError;
        diagnostic.message = std::string(message);
        return diagnostic;
    }
    return parseGnu(line);
}

}
