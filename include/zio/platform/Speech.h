#pragma once

#include <string_view>

#include "zio/core/Platform.h"

namespace zio::platform
{

ZIO_API bool speak(std::string_view utf8);

}
