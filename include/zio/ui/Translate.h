#pragma once

#include <map>
#include <string>

#include "zio/core/Platform.h"

namespace zio::ui
{

ZIO_API void setTranslations(std::map<std::string, std::string> table);
ZIO_API std::string tr(std::string text);

}
