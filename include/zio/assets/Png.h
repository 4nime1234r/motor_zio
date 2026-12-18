#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "zio/assets/Image.h"
#include "zio/core/Platform.h"

namespace zio::assets
{

ZIO_API std::vector<std::uint8_t> encodePng(const Image& image);
ZIO_API bool savePng(const Image& image, const std::string& path);

}
