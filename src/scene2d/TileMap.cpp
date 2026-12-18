#include "zio/scene2d/TileMap.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "zio/renderer/BatchRenderer.h"

namespace zio::scene2d
{

void TileMap::setTexturePath(std::string path)
{
    setTexture(renderer::TextureCache::instance().loadSync(path));
    texturePath_ = std::move(path);
}

void TileMap::setTexture(std::shared_ptr<renderer::Texture> texture)
{
    texture_ = std::move(texture);
    if (texture_ && !customTileSize_)
        tileSize_ = {static_cast<float>(texture_->width) / static_cast<float>(columns_),
                     static_cast<float>(texture_->height) / static_cast<float>(rows_)};
    refreshSize();
}

void TileMap::setTileset(int columns, int rows)
{
    columns_ = std::max(1, columns);
    rows_    = std::max(1, rows);
    if (texture_ && !customTileSize_)
        tileSize_ = {static_cast<float>(texture_->width) / static_cast<float>(columns_),
                     static_cast<float>(texture_->height) / static_cast<float>(rows_)};
    refreshSize();
}

void TileMap::setTileSize(math::Vec2 size)
{
    tileSize_       = {std::max(1.f, size.x), std::max(1.f, size.y)};
    customTileSize_ = true;
    refreshSize();
}

void TileMap::refreshSize()
{
    setContentSize({static_cast<float>(width_) * tileSize_.x, static_cast<float>(height_) * tileSize_.y});
}

void TileMap::setMapSize(int width, int height)
{
    width  = std::max(0, width);
    height = std::max(0, height);
    std::vector<int> next(static_cast<std::size_t>(width) * height, -1);
    for (int y = 0; y < std::min(height, height_); ++y)
        for (int x = 0; x < std::min(width, width_); ++x)
            next[static_cast<std::size_t>(y) * width + x] = tiles_[static_cast<std::size_t>(y) * width_ + x];
    tiles_  = std::move(next);
    width_  = width;
    height_ = height;
    refreshSize();
}

void TileMap::setTile(int x, int y, int tile)
{
    if (inside(x, y))
        tiles_[static_cast<std::size_t>(y) * width_ + x] = tile < 0 ? -1 : tile;
}

int TileMap::tile(int x, int y) const
{
    return inside(x, y) ? tiles_[static_cast<std::size_t>(y) * width_ + x] : -1;
}

void TileMap::fill(int tile)
{
    std::fill(tiles_.begin(), tiles_.end(), tile < 0 ? -1 : tile);
}

void TileMap::setTiles(std::vector<int> tiles)
{
    if (tiles.size() == tiles_.size())
        tiles_ = std::move(tiles);
}

bool TileMap::cellAt(math::Vec2 localPoint, int& x, int& y) const
{
    x = static_cast<int>(std::floor(localPoint.x / tileSize_.x));
    y = static_cast<int>(std::floor(localPoint.y / tileSize_.y));
    return inside(x, y);
}

math::Vec2 TileMap::cellOrigin(int x, int y) const
{
    return {static_cast<float>(x) * tileSize_.x, static_cast<float>(y) * tileSize_.y};
}

void TileMap::onDraw()
{
    if (width_ == 0 || height_ == 0)
        return;
    const render::TextureHandle handle = texture_ ? texture_->handle : render::kInvalidHandle;
    if (texture_ && handle == render::kInvalidHandle)
        return;

    const math::Mat3& world = worldMatrix();
    const float cellU       = 1.f / static_cast<float>(columns_);
    const float cellV       = 1.f / static_cast<float>(rows_);
    auto& batch             = renderer::BatchRenderer::instance();
    const int total         = tileCount();

    for (int y = 0; y < height_; ++y)
    {
        for (int x = 0; x < width_; ++x)
        {
            const int index = tiles_[static_cast<std::size_t>(y) * width_ + x];
            if (index < 0 || index >= total)
                continue;
            const float x0 = static_cast<float>(x) * tileSize_.x;
            const float y0 = static_cast<float>(y) * tileSize_.y;
            const std::array<math::Vec2, 4> corners = {
                world.transformPoint({x0, y0}),
                world.transformPoint({x0 + tileSize_.x, y0}),
                world.transformPoint({x0, y0 + tileSize_.y}),
                world.transformPoint({x0 + tileSize_.x, y0 + tileSize_.y}),
            };
            const float u0 = static_cast<float>(index % columns_) * cellU;
            const float v0 = static_cast<float>(index / columns_) * cellV;
            const std::array<math::Vec2, 4> uvs = {
                math::Vec2{u0, v0},
                math::Vec2{u0 + cellU, v0},
                math::Vec2{u0, v0 + cellV},
                math::Vec2{u0 + cellU, v0 + cellV},
            };
            batch.submitQuad(corners, uvs, color_, handle, pipeline_);
        }
    }
}

}
