#include "zio/assets/Compare.h"

#include <algorithm>
#include <cstdlib>

namespace zio::assets
{

ImageDiff compareImages(const Image& expected, const Image& actual, int channelTolerance)
{
    ImageDiff diff;
    const std::size_t pixels = static_cast<std::size_t>(expected.width) * expected.height;
    if (pixels == 0 || expected.width != actual.width || expected.height != actual.height ||
        expected.pixelsRgba8.size() != pixels * 4 || actual.pixelsRgba8.size() != pixels * 4)
        return diff;

    diff.comparable      = true;
    diff.total           = pixels;
    diff.highlight.width  = expected.width;
    diff.highlight.height = expected.height;
    diff.highlight.pixelsRgba8.resize(pixels * 4);
    for (std::size_t i = 0; i < pixels; ++i)
    {
        int delta = 0;
        for (int c = 0; c < 4; ++c)
            delta = std::max(delta, std::abs(expected.pixelsRgba8[i * 4 + c] - actual.pixelsRgba8[i * 4 + c]));
        diff.maxDelta = std::max(diff.maxDelta, delta);
        const bool differs = delta > channelTolerance;
        diff.different += differs ? 1 : 0;
        std::uint8_t* out = &diff.highlight.pixelsRgba8[i * 4];
        out[0]            = differs ? 255 : static_cast<std::uint8_t>(expected.pixelsRgba8[i * 4] / 4);
        out[1]            = differs ? 0 : static_cast<std::uint8_t>(expected.pixelsRgba8[i * 4 + 1] / 4);
        out[2]            = differs ? 255 : static_cast<std::uint8_t>(expected.pixelsRgba8[i * 4 + 2] / 4);
        out[3]            = 255;
    }
    return diff;
}

}
