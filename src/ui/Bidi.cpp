#include "zio/ui/Bidi.h"

#include <algorithm>
#include <vector>

#include "zio/ui/Text.h"

namespace zio::ui::text
{

namespace
{

struct Forms
{
    char32_t first;
    int count;
};

constexpr Forms kForms[] = {{0xFE80, 1}, {0xFE81, 2}, {0xFE83, 2}, {0xFE85, 2}, {0xFE87, 2}, {0xFE89, 4}, {0xFE8D, 2},
                            {0xFE8F, 4}, {0xFE93, 2}, {0xFE95, 4}, {0xFE99, 4}, {0xFE9D, 4}, {0xFEA1, 4}, {0xFEA5, 4},
                            {0xFEA9, 2}, {0xFEAB, 2}, {0xFEAD, 2}, {0xFEAF, 2}, {0xFEB1, 4}, {0xFEB5, 4}, {0xFEB9, 4},
                            {0xFEBD, 4}, {0xFEC1, 4}, {0xFEC5, 4}, {0xFEC9, 4}, {0xFECD, 4}, {0, 0},      {0, 0},
                            {0, 0},      {0, 0},      {0, 0},      {0, 0},      {0xFED1, 4}, {0xFED5, 4}, {0xFED9, 4},
                            {0xFEDD, 4}, {0xFEE1, 4}, {0xFEE5, 4}, {0xFEE9, 4}, {0xFEED, 2}, {0xFEEF, 2}, {0xFEF1, 4}};

Forms formsOf(char32_t code)
{
    if (code < 0x621 || code > 0x64A)
        return {0, 0};
    return kForms[code - 0x621];
}

bool transparent(char32_t code) { return code >= 0x64B && code <= 0x65F; }

bool strongRight(char32_t code)
{
    return (code >= 0x0590 && code <= 0x05FF) || (code >= 0x0600 && code <= 0x06FF && !(code >= 0x0660 && code <= 0x0669)) ||
           (code >= 0x0750 && code <= 0x077F) || (code >= 0xFB1D && code <= 0xFDFF) || (code >= 0xFE70 && code <= 0xFEFF);
}

bool digit(char32_t code) { return (code >= '0' && code <= '9') || (code >= 0x0660 && code <= 0x0669); }

bool strongLeft(char32_t code)
{
    if ((code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z'))
        return true;
    return code >= 0x00C0 && !strongRight(code) && !digit(code) && !(code >= 0x2000 && code <= 0x2BFF) &&
           !(code >= 0x3000 && code <= 0x303F);
}

char32_t mirrored(char32_t code)
{
    switch (code)
    {
    case '(': return ')';
    case ')': return '(';
    case '[': return ']';
    case ']': return '[';
    case '{': return '}';
    case '}': return '{';
    case '<': return '>';
    case '>': return '<';
    default: return code;
    }
}

std::vector<char32_t> shape(const std::vector<char32_t>& input)
{
    const auto neighbour = [&](std::size_t from, int step) -> char32_t {
        for (std::ptrdiff_t i = static_cast<std::ptrdiff_t>(from) + step;
             i >= 0 && i < static_cast<std::ptrdiff_t>(input.size()); i += step)
            if (!transparent(input[static_cast<std::size_t>(i)]))
                return input[static_cast<std::size_t>(i)];
        return 0;
    };
    const auto joinsForward = [](char32_t code) { return code == 0x640 || formsOf(code).count == 4; };
    const auto joinsBack    = [](char32_t code) { return code == 0x640 || formsOf(code).count >= 2; };

    std::vector<char32_t> out;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const char32_t code = input[i];
        const Forms forms   = formsOf(code);
        if (forms.count == 0)
        {
            out.push_back(code);
            continue;
        }
        const bool back = forms.count >= 2 && joinsForward(neighbour(i, -1));
        if (code == 0x644 && i + 1 < input.size())
        {
            const char32_t next     = input[i + 1];
            const char32_t ligature = next == 0x622 ? 0xFEF5 : next == 0x623 ? 0xFEF7 : next == 0x625 ? 0xFEF9
                                      : next == 0x627 ? 0xFEFB : 0;
            if (ligature)
            {
                out.push_back(ligature + (back ? 1 : 0));
                ++i;
                continue;
            }
        }
        const bool forward = forms.count == 4 && joinsBack(neighbour(i, 1));
        const int form     = back && forward ? 3 : forward ? 2 : back ? 1 : 0;
        out.push_back(forms.first + static_cast<char32_t>(form));
    }
    return out;
}

}

bool hasRightToLeft(std::string_view utf8)
{
    std::size_t index = 0;
    while (index < utf8.size())
        if (static_cast<unsigned char>(utf8[index]) < 0xD6)
            ++index;
        else if (strongRight(decode(utf8, index)))
            return true;
    return false;
}

std::string visualOrder(std::string_view utf8)
{
    if (!hasRightToLeft(utf8))
        return std::string(utf8);

    std::vector<char32_t> logical;
    for (std::size_t index = 0; index < utf8.size();)
        logical.push_back(decode(utf8, index));
    const std::vector<char32_t> codes = shape(logical);

    int base = 0;
    for (const char32_t code : codes)
    {
        if (strongRight(code))
        {
            base = 1;
            break;
        }
        if (strongLeft(code))
            break;
    }

    std::vector<int> level(codes.size(), -1);
    bool afterRight = base == 1;
    for (std::size_t i = 0; i < codes.size(); ++i)
    {
        if (strongRight(codes[i]))
        {
            level[i]   = 1;
            afterRight = true;
        }
        else if (strongLeft(codes[i]))
        {
            level[i]   = base == 0 ? 0 : 2;
            afterRight = false;
        }
        else if (digit(codes[i]))
            level[i] = base == 1 || afterRight ? 2 : 0;
    }
    for (std::size_t i = 0; i < codes.size();)
    {
        if (level[i] >= 0)
        {
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < codes.size() && level[end] < 0)
            ++end;
        const auto direction = [&](std::ptrdiff_t at) {
            if (at < 0 || at >= static_cast<std::ptrdiff_t>(codes.size()))
                return base;
            const std::size_t k = static_cast<std::size_t>(at);
            return level[k] == 1 || digit(codes[k]) ? 1 : 0;
        };
        const int before = direction(static_cast<std::ptrdiff_t>(i) - 1);
        const int after  = direction(static_cast<std::ptrdiff_t>(end));
        const int side   = before == after ? before : base;
        const int fill   = side == 1 ? 1 : base == 1 ? 2 : 0;
        for (; i < end; ++i)
            level[i] = fill;
    }

    std::vector<std::size_t> order(codes.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    for (int current = 2; current >= 1; --current)
        for (std::size_t i = 0; i < order.size();)
        {
            if (level[order[i]] < current)
            {
                ++i;
                continue;
            }
            std::size_t end = i;
            while (end < order.size() && level[order[end]] >= current)
                ++end;
            std::reverse(order.begin() + static_cast<std::ptrdiff_t>(i), order.begin() + static_cast<std::ptrdiff_t>(end));
            i = end;
        }

    std::string out;
    for (const std::size_t i : order)
        append(out, level[i] % 2 ? mirrored(codes[i]) : codes[i]);
    return out;
}

}
