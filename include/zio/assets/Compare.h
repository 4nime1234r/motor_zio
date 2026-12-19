#pragma once

#include <cstddef>

#include "zio/assets/Image.h"
#include "zio/core/Platform.h"

namespace zio::assets
{

struct ImageDiff
{
    bool comparable       = false;
    std::size_t different = 0;
    std::size_t total     = 0;
    int maxDelta          = 0;
    Image highlight;

    double ratio() const { return total ? static_cast<double>(different) / static_cast<double>(total) : 1.0; }
};

ZIO_API ImageDiff compareImages(const Image& expected, const Image& actual, int channelTolerance = 0);

}
