#include "zio/ui/Translate.h"

namespace zio::ui
{

namespace
{

std::map<std::string, std::string>& table()
{
    static std::map<std::string, std::string> translations;
    return translations;
}

}

void setTranslations(std::map<std::string, std::string> translations) { table() = std::move(translations); }

std::string tr(std::string text)
{
    const auto it = table().find(text);
    return it == table().end() ? text : it->second;
}

}
