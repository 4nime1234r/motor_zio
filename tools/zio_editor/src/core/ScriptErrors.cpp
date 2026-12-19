#include "core/ScriptErrors.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string_view>
#include <vector>

namespace zio_editor
{

namespace
{

enum class Kind
{
    Cpp,
    CSharp,
    Lua
};

Kind kindOf(const zio::ui::Diagnostic& diagnostic)
{
    const std::string extension = std::filesystem::path(diagnostic.file).extension().string();
    return extension == ".cs" ? Kind::CSharp : extension == ".lua" ? Kind::Lua : Kind::Cpp;
}

std::string codeOf(const zio::ui::Diagnostic& diagnostic)
{
    if (!diagnostic.code.empty())
        return diagnostic.code;
    const std::string& message = diagnostic.message;
    const std::size_t colon = message.find(':');
    if (colon == std::string::npos || colon < 3 || colon > 8)
        return {};
    const std::string code = message.substr(0, colon);
    return code.front() == 'C' && std::isdigit(static_cast<unsigned char>(code.back())) ? code : std::string();
}

std::vector<std::string> quotedWords(const std::string& message)
{
    std::vector<std::string> out;
    for (std::size_t i = 0; i < message.size(); ++i)
    {
        const char quote = message[i];
        if (quote != '\'' && quote != '"')
            continue;
        const std::size_t close = message.find(quote, i + 1);
        if (close == std::string::npos)
            break;
        out.push_back(message.substr(i + 1, close - i - 1));
        i = close;
    }
    return out;
}

bool wordChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

std::string shortName(std::string name)
{
    const std::size_t scope = name.find_last_of(":.");
    if (scope != std::string::npos)
        name.erase(0, scope + 1);
    return name;
}

std::string wrongName(const zio::ui::Diagnostic& diagnostic)
{
    const std::string& message           = diagnostic.message;
    const std::vector<std::string> words = quotedWords(message);
    const std::string code               = codeOf(diagnostic);
    if (code == "C2065" || code == "C3861" || code == "C2039" || code == "CS0103" || code == "CS0246")
        return words.empty() ? std::string() : shortName(words.front());
    if (code == "CS1061" || code == "CS0117")
        return words.size() > 1 ? words[1] : std::string();
    if (kindOf(diagnostic) == Kind::Lua && message.find("a nil value (") != std::string::npos)
        return words.empty() ? std::string() : words.back();
    return {};
}

bool missingSemicolon(const zio::ui::Diagnostic& diagnostic)
{
    const std::string code = codeOf(diagnostic);
    return code == "CS1002" ||
           ((code == "C2143" || code == "C2146") && diagnostic.message.find("';'") != std::string::npos);
}

std::size_t distance(const std::string& a, const std::string& b)
{
    std::vector<std::vector<std::size_t>> cost(a.size() + 1, std::vector<std::size_t>(b.size() + 1, 0));
    for (std::size_t i = 0; i <= a.size(); ++i)
        cost[i][0] = i;
    for (std::size_t j = 0; j <= b.size(); ++j)
        cost[0][j] = j;
    const auto same = [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    };
    for (std::size_t i = 1; i <= a.size(); ++i)
        for (std::size_t j = 1; j <= b.size(); ++j)
        {
            cost[i][j] = (std::min)({cost[i - 1][j] + 1, cost[i][j - 1] + 1, cost[i - 1][j - 1] + (same(a[i - 1], b[j - 1]) ? 0u : 1u)});
            if (i > 1 && j > 1 && same(a[i - 1], b[j - 2]) && same(a[i - 2], b[j - 1]))
                cost[i][j] = (std::min)(cost[i][j], cost[i - 2][j - 2] + 1);
        }
    return cost[a.size()][b.size()];
}

const std::vector<std::string>& engineNames(Kind kind)
{
    static const std::vector<std::string> cpp = {
        "node",       "setPosition", "position",   "setRotation", "rotation",  "setScale", "scale",     "setName",
        "name",       "setVisible",  "isVisible",  "addChild",    "parent",    "children", "onStart",   "onUpdate",
        "onDestroy",  "Script",      "Node3D",     "MeshNode",    "LightNode", "Vec3",     "Vec2",      "Quaternion",
        "fromAxisAngle", "fromEulerDegrees", "markForDestroy", "setColor", "InputManager", "isKeyDown", "ZIO_SCRIPT"};
    static const std::vector<std::string> csharp = {
        "Node",     "Position",  "Rotation",  "Scale",    "Name",     "Visible",     "Create",    "Destroy",
        "FindChild", "Parent",   "GetChild",  "ChildCount", "SetMesh", "SetColor",   "SetTexture", "SetLight",
        "Instantiate", "Log",    "Info",      "Error",    "Input",    "IsKeyDown",   "IsMouseDown", "Physics",
        "Body",     "Audio",     "Play",      "Scenes",   "Load",     "Script",      "OnStart",   "OnUpdate",
        "OnDestroy", "Vector3",  "Quaternion", "Console", "Math",     "MathF"};
    static const std::vector<std::string> lua = {
        "position",  "setPosition", "move",     "rotation",    "setRotation", "rotate",   "setEuler",  "scale",
        "setScale",  "name",        "setName",  "visible",     "setVisible",  "create",   "instantiate", "destroy",
        "parent",    "childCount",  "child",    "find",        "setMesh",     "setTexture", "setColor", "setLight",
        "node",      "input",       "key",      "mouse",       "mousePosition", "log",    "info",      "error",
        "scene",     "load",        "audio",    "play",        "music",       "stop",     "physics",   "sphere",
        "box",       "capsule",     "velocity", "setVelocity", "impulse",     "force",    "raycast",   "follow",
        "print",     "ipairs",      "pairs",    "tostring",    "tonumber",    "math",     "string",    "table",
        "floor",     "insert",      "format",   "random"};
    return kind == Kind::Cpp ? cpp : kind == Kind::CSharp ? csharp : lua;
}

struct Lines
{
    std::vector<std::string> list;
    std::string eol = "\n";

    explicit Lines(const std::string& source)
    {
        if (source.find("\r\n") != std::string::npos)
            eol = "\r\n";
        std::size_t from = 0;
        for (;;)
        {
            const std::size_t end = source.find('\n', from);
            std::string line      = source.substr(from, end == std::string::npos ? std::string::npos : end - from);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            list.push_back(std::move(line));
            if (end == std::string::npos)
                break;
            from = end + 1;
        }
    }

    std::string join() const
    {
        std::string out;
        for (std::size_t i = 0; i < list.size(); ++i)
            out += (i ? eol : std::string()) + list[i];
        return out;
    }
};

std::size_t codeEnd(const std::string& line, Kind kind)
{
    char quote      = 0;
    std::size_t end = line.size();
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const char c = line[i];
        if (quote)
        {
            if (c == '\\')
                ++i;
            else if (c == quote)
                quote = 0;
            continue;
        }
        if (c == '"' || c == '\'')
            quote = c;
        else if (i + 1 < line.size() && c == line[i + 1] && c == (kind == Kind::Lua ? '-' : '/'))
        {
            end = i;
            break;
        }
    }
    while (end > 0 && std::isspace(static_cast<unsigned char>(line[end - 1])))
        --end;
    return end;
}

std::size_t indentOf(const std::string& line)
{
    const std::size_t at = line.find_first_not_of(" \t");
    return at == std::string::npos ? line.size() : at;
}

std::optional<std::size_t> significantBefore(const Lines& lines, std::size_t index, Kind kind)
{
    while (index-- > 0)
        if (codeEnd(lines.list[index], kind) > 0)
            return index;
    return std::nullopt;
}

std::optional<QuickFix> fixSemicolon(const zio::ui::Diagnostic& diagnostic, Lines lines, Kind kind)
{
    std::size_t index = diagnostic.line - 1;
    std::size_t at    = 0;
    const bool exact = kind == Kind::CSharp || !diagnostic.code.empty();
    if (exact && diagnostic.column > 0 && diagnostic.column - 1 <= lines.list[index].size() &&
        (kind == Kind::CSharp ||
         lines.list[index].substr(0, diagnostic.column - 1).find_first_not_of(" \t") != std::string::npos))
        at = diagnostic.column - 1;
    else
    {
        const auto previous = significantBefore(lines, index, kind);
        if (!previous)
            return std::nullopt;
        index = *previous;
        at    = codeEnd(lines.list[index], kind);
    }
    std::string& line = lines.list[index];
    if (at > 0 && (line[at - 1] == ';' || line[at - 1] == '{'))
        return std::nullopt;
    line.insert(at, ";");
    return QuickFix{"Añadir ';' en la línea " + std::to_string(index + 1), lines.join()};
}

std::optional<QuickFix> fixName(const zio::ui::Diagnostic& diagnostic, const std::string& source, Lines lines, Kind kind)
{
    const std::string wrong = wrongName(diagnostic);
    if (wrong.size() < 2)
        return std::nullopt;

    std::set<std::string> candidates(engineNames(kind).begin(), engineNames(kind).end());
    for (std::size_t i = 0; i < source.size();)
    {
        if (!wordChar(source[i]))
        {
            ++i;
            continue;
        }
        const std::size_t from = i;
        while (i < source.size() && wordChar(source[i]))
            ++i;
        if (!std::isdigit(static_cast<unsigned char>(source[from])))
            candidates.insert(source.substr(from, i - from));
    }
    candidates.erase(wrong);

    const std::size_t allowed = wrong.size() <= 3 ? 1 : 2;
    std::string best;
    std::size_t bestCost = allowed + 1;
    bool tie             = false;
    bool bestKnown       = false;
    for (const std::string& candidate : candidates)
    {
        const std::size_t cost = distance(wrong, candidate);
        const auto& names      = engineNames(kind);
        const bool known       = std::find(names.begin(), names.end(), candidate) != names.end();
        if (cost < bestCost || (cost == bestCost && known && !bestKnown))
        {
            best      = candidate;
            bestCost  = cost;
            bestKnown = known;
            tie       = false;
        }
        else if (cost == bestCost && known == bestKnown)
            tie = true;
    }
    if (best.empty() || tie)
        return std::nullopt;

    std::string& line = lines.list[diagnostic.line - 1];
    bool replaced     = false;
    for (std::size_t at = line.find(wrong); at != std::string::npos; at = line.find(wrong, at))
    {
        const bool whole = (at == 0 || !wordChar(line[at - 1])) &&
                           (at + wrong.size() >= line.size() || !wordChar(line[at + wrong.size()]));
        if (whole)
        {
            line.replace(at, wrong.size(), best);
            at += best.size();
            replaced = true;
        }
        else
            at += wrong.size();
    }
    if (!replaced)
        return std::nullopt;
    return QuickFix{"Cambiar '" + wrong + "' por '" + best + "'", lines.join()};
}

struct Known
{
    const char* name;
    const char* line;
};

std::string standardImport(const std::string& name, Kind kind)
{
    static const Known cpp[] = {
        {"vector", "#include <vector>"},     {"string", "#include <string>"},       {"map", "#include <map>"},
        {"set", "#include <set>"},           {"array", "#include <array>"},         {"deque", "#include <deque>"},
        {"unordered_map", "#include <unordered_map>"},  {"unique_ptr", "#include <memory>"},
        {"shared_ptr", "#include <memory>"}, {"make_unique", "#include <memory>"},  {"make_shared", "#include <memory>"},
        {"function", "#include <functional>"},          {"optional", "#include <optional>"},
        {"sort", "#include <algorithm>"},    {"find_if", "#include <algorithm>"},   {"clamp", "#include <algorithm>"},
        {"sin", "#include <cmath>"},         {"cos", "#include <cmath>"},           {"sqrt", "#include <cmath>"},
        {"atan2", "#include <cmath>"},       {"rand", "#include <cstdlib>"},        {"printf", "#include <cstdio>"},
        {"InputManager", "#include \"zio/input/InputManager.h\""},
        {"World3D", "#include \"zio/physics3d/World3D.h\""},
        {"AudioManager", "#include \"zio/audio/AudioManager.h\""}};
    static const Known csharp[] = {
        {"List", "using System.Collections.Generic;"},       {"Dictionary", "using System.Collections.Generic;"},
        {"HashSet", "using System.Collections.Generic;"},    {"Queue", "using System.Collections.Generic;"},
        {"Stack", "using System.Collections.Generic;"},      {"IEnumerator", "using System.Collections;"},
        {"Random", "using System;"},                         {"Exception", "using System;"},
        {"Action", "using System;"},                         {"Func", "using System;"},
        {"File", "using System.IO;"},                        {"Path", "using System.IO;"},
        {"StringBuilder", "using System.Text;"},             {"Task", "using System.Threading.Tasks;"}};
    if (kind == Kind::Cpp)
        for (const Known& known : cpp)
            if (name == known.name)
                return known.line;
    if (kind == Kind::CSharp)
        for (const Known& known : csharp)
            if (name == known.name)
                return known.line;
    return {};
}

std::optional<QuickFix> fixImport(const zio::ui::Diagnostic& diagnostic, const std::string& source, Lines lines, Kind kind)
{
    const std::string code = codeOf(diagnostic);
    const std::vector<std::string> words = quotedWords(diagnostic.message);
    if (words.empty())
        return std::nullopt;
    std::string name = shortName(words.front());
    name             = name.substr(0, name.find('<'));
    std::string wanted = code == "C2065" || code == "C3861" || code == "C2039" || code == "CS0246" || code == "CS0103"
                             ? standardImport(name, kind)
                             : std::string();
    if (wanted.empty() && kind == Kind::CSharp && (code == "CS0246" || code == "CS0103"))
    {
        static const std::set<std::string> zio = {"Script", "Node",  "Log",   "Input", "Key",   "Physics",
                                                  "Body",   "Audio", "Sound", "Scenes", "Bus",  "MouseButton"};
        static const std::set<std::string> numerics = {"Vector3", "Vector2", "Vector4", "Quaternion"};
        if (zio.count(name))
            wanted = "using Zio;";
        else if (numerics.count(name))
            wanted = "using System.Numerics;";
        else if (name == "Math" || name == "MathF" || name == "Console")
            wanted = "using System;";
    }
    else if (wanted.empty() && kind == Kind::Cpp && (code == "C2504" || code == "C2065" || code == "C2027" || code == "C2061" || code == "C3646"))
    {
        if (name == "Script")
            wanted = "#include \"zio/scripting/Script.h\"";
        else if (name == "Node3D" || name == "MeshNode" || name == "LightNode")
            wanted = "#include \"zio/scene3d/Node3D.h\"";
    }
    if (wanted.empty() || source.find(wanted) != std::string::npos)
        return std::nullopt;
    lines.list.insert(lines.list.begin(), wanted);
    return QuickFix{"Añadir " + wanted, lines.join()};
}

std::optional<QuickFix> fixClosing(const zio::ui::Diagnostic& diagnostic, Lines lines, Kind kind)
{
    const std::string code = codeOf(diagnostic);
    if (code == "C1075" || code == "CS1513")
    {
        while (!lines.list.empty() && lines.list.back().empty())
            lines.list.pop_back();
        bool type = false;
        for (std::size_t i = diagnostic.line > 1 ? diagnostic.line - 2 : 0; kind == Kind::Cpp && i < diagnostic.line; ++i)
            type = type || lines.list[i].starts_with("class ") || lines.list[i].starts_with("struct ");
        lines.list.push_back(type ? "};" : "}");
        lines.list.push_back("");
        return QuickFix{type ? "Añadir '};' al final" : "Añadir '}' al final", lines.join()};
    }
    if (code == "CS1026" && diagnostic.column > 0 && diagnostic.column - 1 <= lines.list[diagnostic.line - 1].size())
    {
        lines.list[diagnostic.line - 1].insert(diagnostic.column - 1, ")");
        return QuickFix{"Añadir ')' en la línea " + std::to_string(diagnostic.line), lines.join()};
    }
    return std::nullopt;
}

std::optional<QuickFix> fixQuote(const zio::ui::Diagnostic& diagnostic, Lines lines, Kind kind)
{
    const std::string code = codeOf(diagnostic);
    if (code != "C2001" && code != "CS1010" && diagnostic.message.find("unfinished string") == std::string::npos)
        return std::nullopt;
    std::string& line = lines.list[diagnostic.line - 1];
    char quote        = 0;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        if (quote && line[i] == '\\')
            ++i;
        else if (quote && line[i] == quote)
            quote = 0;
        else if (!quote && (line[i] == '"' || line[i] == '\''))
            quote = line[i];
    }
    if (!quote)
        return std::nullopt;
    std::size_t at = line.find_last_not_of(" \t");
    at             = at == std::string::npos ? 0 : at + 1;
    if (kind != Kind::Lua && at > 0 && line[at - 1] == ';')
        --at;
    while (at > 0 && line[at - 1] == ')')
        --at;
    line.insert(at, 1, quote);
    return QuickFix{"Cerrar las comillas en la línea " + std::to_string(diagnostic.line), lines.join()};
}

bool replaceOutsideText(std::string& line, const std::string& from, const std::string& to)
{
    char quote    = 0;
    bool replaced = false;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        if (quote)
        {
            if (line[i] == '\\')
                ++i;
            else if (line[i] == quote)
                quote = 0;
        }
        else if (line[i] == '"' || line[i] == '\'')
            quote = line[i];
        else if (line.compare(i, from.size(), from) == 0)
        {
            line.replace(i, from.size(), to);
            i += to.size() - 1;
            replaced = true;
        }
    }
    return replaced;
}

std::optional<QuickFix> fixLuaHabits(const zio::ui::Diagnostic& diagnostic, Lines lines)
{
    const std::string& message = diagnostic.message;
    std::string& line          = lines.list[diagnostic.line - 1];
    const std::string number   = std::to_string(diagnostic.line);
    if (message.find("zio.Node expected") != std::string::npos || message.find("calling on bad self") != std::string::npos ||
        message.find("bad argument #1 to") != std::string::npos)
    {
        const std::vector<std::string> words = quotedWords(message);
        if (!words.empty() && replaceOutsideText(line, "." + shortName(words.front()) + "(", ":" + shortName(words.front()) + "("))
            return QuickFix{"Llamar a '" + shortName(words.front()) + "' con ':' en la línea " + number, lines.join()};
    }
    if (message.find("expected") == std::string::npos && message.find("unexpected symbol") == std::string::npos &&
        message.find("syntax error") == std::string::npos)
        return std::nullopt;
    for (const auto& [wrong, right] : {std::pair<const char*, const char*>{"!=", "~="}, {"&&", " and "}, {"||", " or "}})
        if (replaceOutsideText(line, wrong, right))
            return QuickFix{std::string("Cambiar '") + wrong + "' por '" + (right[0] == ' ' ? std::string(right + 1, std::string(right).size() - 2) : right) +
                                "' en la línea " + number,
                            lines.join()};
    if (message.find("<eof> expected near 'end'") != std::string::npos && indentOf(line) < line.size() &&
        line.substr(indentOf(line), codeEnd(line, Kind::Lua) - indentOf(line)) == "end")
    {
        lines.list.erase(lines.list.begin() + static_cast<std::ptrdiff_t>(diagnostic.line - 1));
        return QuickFix{"Quitar el 'end' que sobra en la línea " + number, lines.join()};
    }
    return std::nullopt;
}

std::optional<QuickFix> fixSharpTypes(const zio::ui::Diagnostic& diagnostic, Lines lines)
{
    const std::string code = codeOf(diagnostic);
    std::string& line      = lines.list[diagnostic.line - 1];
    if (code != "CS0664" && !(code == "CS0266" && diagnostic.message.find("\"float\"") != std::string::npos))
        return std::nullopt;
    bool changed = false;
    char quote   = 0;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        if (quote)
        {
            if (line[i] == '\\')
                ++i;
            else if (line[i] == quote)
                quote = 0;
            continue;
        }
        if (line[i] == '"' || line[i] == '\'')
        {
            quote = line[i];
            continue;
        }
        if (!std::isdigit(static_cast<unsigned char>(line[i])) || (i > 0 && (wordChar(line[i - 1]) || line[i - 1] == '.')))
            continue;
        std::size_t end = i;
        bool decimal    = false;
        while (end < line.size() && (std::isdigit(static_cast<unsigned char>(line[end])) || line[end] == '.'))
            decimal = line[end++] == '.' || decimal;
        if (decimal && (end >= line.size() || !wordChar(line[end])))
        {
            line.insert(end, "f");
            changed = true;
        }
        i = end;
    }
    if (!changed)
        return std::nullopt;
    return QuickFix{"Escribir los decimales como float (con f) en la línea " + std::to_string(diagnostic.line), lines.join()};
}

std::optional<QuickFix> fixExtraBrace(const zio::ui::Diagnostic& diagnostic, Lines lines)
{
    const std::string code = codeOf(diagnostic);
    if (code != "CS1022" && code != "C2059" && code != "C2143")
        return std::nullopt;
    const std::string& line = lines.list[diagnostic.line - 1];
    const std::size_t from  = indentOf(line);
    if (from >= line.size() || (line.substr(from) != "}" && line.substr(from) != "};"))
        return std::nullopt;
    int balance = 0;
    for (const std::string& each : lines.list)
        for (std::size_t i = 0; i < codeEnd(each, Kind::Cpp); ++i)
            balance += each[i] == '{' ? 1 : each[i] == '}' ? -1 : 0;
    if (balance >= 0)
        return std::nullopt;
    lines.list.erase(lines.list.begin() + static_cast<std::ptrdiff_t>(diagnostic.line - 1));
    return QuickFix{"Quitar la llave que sobra en la línea " + std::to_string(diagnostic.line), lines.join()};
}

std::size_t openedAt(const std::string& message)
{
    const std::size_t at = message.find(" at line ");
    if (at == std::string::npos)
        return 0;
    std::size_t line = 0;
    for (std::size_t i = at + 9; i < message.size() && std::isdigit(static_cast<unsigned char>(message[i])) && line < 1000000; ++i)
        line = line * 10 + static_cast<std::size_t>(message[i] - '0');
    return line;
}

std::optional<QuickFix> fixLua(const zio::ui::Diagnostic& diagnostic, Lines lines)
{
    const std::string& message = diagnostic.message;
    const std::size_t index    = diagnostic.line - 1;
    const std::size_t opened   = openedAt(message);

    if (message.find("'end' expected") != std::string::npos)
    {
        std::size_t at     = lines.list.size();
        std::string indent;
        if (opened > 0 && opened <= lines.list.size())
        {
            const std::size_t level = indentOf(lines.list[opened - 1]);
            indent                  = lines.list[opened - 1].substr(0, level);
            for (std::size_t i = opened; i < lines.list.size(); ++i)
                if (codeEnd(lines.list[i], Kind::Lua) > 0 && indentOf(lines.list[i]) <= level)
                {
                    at = i;
                    break;
                }
        }
        while (at > 0 && codeEnd(lines.list[at - 1], Kind::Lua) == 0)
            --at;
        lines.list.insert(lines.list.begin() + static_cast<std::ptrdiff_t>(at), indent + "end");
        return QuickFix{"Añadir 'end' en la línea " + std::to_string(at + 1), lines.join()};
    }

    for (const char* closing : {")", "]", "}"})
    {
        if (message.find(std::string("'") + closing + "' expected") == std::string::npos)
            continue;
        std::size_t target = index;
        if (opened > 0)
            target = opened - 1;
        else if (const auto previous = significantBefore(lines, index, Kind::Lua);
                 previous && message.find("near <eof>") != std::string::npos)
            target = *previous;
        if (target >= lines.list.size())
            return std::nullopt;
        lines.list[target].insert(codeEnd(lines.list[target], Kind::Lua), closing);
        return QuickFix{std::string("Añadir '") + closing + "' en la línea " + std::to_string(target + 1), lines.join()};
    }

    for (const char* word : {"then", "do"})
    {
        if (message.find(std::string("'") + word + "' expected") == std::string::npos)
            continue;
        const auto previous = significantBefore(lines, index, Kind::Lua);
        std::size_t target  = index;
        const std::string opener = std::string(word) == "then" ? "if " : "";
        const bool here          = codeEnd(lines.list[index], Kind::Lua) > 0 &&
                          (opener.empty() ? (lines.list[index].find("while ") != std::string::npos ||
                                             lines.list[index].find("for ") != std::string::npos)
                                          : lines.list[index].find(opener) != std::string::npos);
        if (!here && previous)
            target = *previous;
        std::string& line = lines.list[target];
        if (message.find("near '='") != std::string::npos)
        {
            const std::size_t equals = line.find(" = ");
            if (equals == std::string::npos)
                return std::nullopt;
            line.replace(equals, 3, " == ");
            return QuickFix{"Comparar con '==' en la línea " + std::to_string(target + 1), lines.join()};
        }
        line.insert(codeEnd(line, Kind::Lua), std::string(" ") + word);
        return QuickFix{std::string("Añadir '") + word + "' en la línea " + std::to_string(target + 1), lines.join()};
    }
    return std::nullopt;
}

}

ErrorReport describeError(const zio::ui::Diagnostic& diagnostic)
{
    const Kind kind            = kindOf(diagnostic);
    const std::string& message = diagnostic.message;
    const std::string code     = codeOf(diagnostic);
    const std::string name     = wrongName(diagnostic);
    const auto has             = [&](const char* text) { return message.find(text) != std::string::npos; };

    ErrorReport report;
    if (missingSemicolon(diagnostic))
        report.what = "Falta un punto y coma";
    else if (code == "C2065" || code == "C3861" || code == "CS0103" || code == "CS0246")
        report.what = "No existe nada llamado '" + name + "': está mal escrito o falta declararlo";
    else if (code == "C2039" || code == "CS1061" || code == "CS0117")
        report.what = "'" + name + "' no existe en ese objeto";
    else if (code == "C2440" || code == "CS0029" || code == "CS0266")
        report.what = "El tipo del valor no sirve donde se está usando";
    else if (code == "C1075" || code == "CS1513")
        report.what = "Falta cerrar una llave";
    else if (code == "CS1026")
        report.what = "Falta cerrar un paréntesis";
    else if (code == "C1083")
        report.what = "No se encuentra un archivo incluido";
    else if (code == "C2504")
        report.what = "La clase de la que hereda el script no está definida";
    else if (kind == Kind::Lua && has("'end' expected"))
        report.what = "Falta un 'end'";
    else if (kind == Kind::Lua && has("' expected"))
        report.what = "Falta un símbolo o una palabra en la sintaxis";
    else if (kind == Kind::Lua && has("attempt to call a nil value"))
        report.what = "Se llama a '" + name + "', que no existe";
    else if (kind == Kind::Lua && has("attempt to index a nil value"))
        report.what = "Se usa algo que todavía no tiene valor (nil)";
    else if (kind == Kind::Lua && has("attempt to perform arithmetic"))
        report.what = "Se hace una cuenta con algo que no es un número";
    else if (kind == Kind::Lua && has("unexpected symbol"))
        report.what = "Hay un símbolo que no toca";
    else if (has("acceso a memoria no valida"))
        report.what = "Se usa un puntero vacío o algo que ya se borró";
    else if (has("division entre cero") || has("DivideByZeroException"))
        report.what = "Se divide entre cero";
    else if (code == "C2001" || code == "CS1010" || has("unfinished string"))
        report.what = "Faltan las comillas de cierre";
    else if (code == "CS0664")
        report.what = "Un número con decimales necesita la f de float";
    else if (has("NullReferenceException"))
        report.what = "Se usa un objeto que está vacío (null)";
    else if (has("IndexOutOfRangeException") || has("ArgumentOutOfRangeException"))
        report.what = "Se pide un elemento que está fuera de la lista";
    else if (!diagnostic.error)
        report.what = "Aviso del compilador";
    else
        report.what = "Error en el script";

    const std::string language = kind == Kind::Cpp ? "C++" : kind == Kind::CSharp ? "C#" : "Lua";
    const bool running         = has(" en On") || has(" en on");
    report.origin              = std::filesystem::path(diagnostic.file).filename().string() + ", línea " +
                    std::to_string(diagnostic.line) + " · " + (running ? "mientras se ejecutaba el script de " : "al compilar ") +
                    language;
    return report;
}

std::optional<QuickFix> suggestFix(const zio::ui::Diagnostic& diagnostic, const std::string& source)
{
    Lines lines(source);
    if (diagnostic.line == 0 || diagnostic.line > lines.list.size())
        return std::nullopt;
    const Kind kind = kindOf(diagnostic);
    if (auto fix = fixQuote(diagnostic, lines, kind))
        return fix;
    if (kind == Kind::Lua)
        if (auto fix = fixLuaHabits(diagnostic, lines))
            return fix;
    if (kind == Kind::CSharp)
        if (auto fix = fixSharpTypes(diagnostic, lines))
            return fix;
    if (kind != Kind::Lua)
        if (auto fix = fixExtraBrace(diagnostic, lines))
            return fix;
    if (missingSemicolon(diagnostic))
        return fixSemicolon(diagnostic, lines, kind);
    if (auto fix = fixImport(diagnostic, source, lines, kind))
        return fix;
    if (auto fix = fixName(diagnostic, source, lines, kind))
        return fix;
    if (kind == Kind::Lua)
        return fixLua(diagnostic, lines);
    return fixClosing(diagnostic, lines, kind);
}

}
