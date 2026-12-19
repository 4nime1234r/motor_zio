#pragma once

#include <string>
#include <string_view>

#include "zio/core/Platform.h"

namespace zio::ui::text
{

ZIO_API bool hasRightToLeft(std::string_view utf8);
ZIO_API std::string visualOrder(std::string_view utf8);

}
