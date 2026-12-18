#pragma once

#include <memory>
#include <string>
#include <vector>

#include "zio/core/Platform.h"

namespace zio::renderer
{

struct AtlasRegion
{
    std::string name;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

class ZIO_API TextureAtlas
{
public:
    static std::shared_ptr<TextureAtlas> load(const std::string& path, std::string* error = nullptr);
    static bool parse(const std::string& json, const std::string& directory, TextureAtlas& out, std::string* error = nullptr);

    const std::string& texturePath() const { return texture_; }
    int width() const { return width_; }
    int height() const { return height_; }
    const std::vector<AtlasRegion>& regions() const { return regions_; }
    const AtlasRegion* find(const std::string& name) const;

    std::string serialize(const std::string& textureFileName) const;

    void setSize(int width, int height)
    {
        width_  = width;
        height_ = height;
    }
    void addRegion(AtlasRegion region) { regions_.push_back(std::move(region)); }

private:
    std::string texture_;
    int width_  = 0;
    int height_ = 0;
    std::vector<AtlasRegion> regions_;
};

struct AtlasPackOptions
{
    int maxSize = 4096;
    int padding = 1;
};

ZIO_API bool packAtlas(const std::vector<std::string>& images, const std::string& outputBase,
                       const AtlasPackOptions& options = {}, std::string* error = nullptr);

}
