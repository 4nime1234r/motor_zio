#pragma once

#include <memory>
#include <string>
#include <vector>

#include "zio/core/Platform.h"
#include "zio/render/Types.h"
#include "zio/renderer/Color.h"
#include "zio/renderer/Texture.h"
#include "zio/scene2d/Node.h"

namespace zio::scene2d
{

class ZIO_API TileMap final : public Node
{
public:
    TileMap() = default;

    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    void setTexture(std::shared_ptr<renderer::Texture> texture);
    const std::shared_ptr<renderer::Texture>& texture() const { return texture_; }

    void setTileset(int columns, int rows);
    int tilesetColumns() const { return columns_; }
    int tilesetRows() const { return rows_; }
    int tileCount() const { return columns_ * rows_; }

    void setTileSize(math::Vec2 size);
    math::Vec2 tileSize() const { return tileSize_; }

    void setMapSize(int width, int height);
    int mapWidth() const { return width_; }
    int mapHeight() const { return height_; }

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }
    void setTile(int x, int y, int tile);
    int tile(int x, int y) const;
    void fill(int tile);
    void clear() { fill(-1); }
    const std::vector<int>& tiles() const { return tiles_; }
    void setTiles(std::vector<int> tiles);

    bool cellAt(math::Vec2 localPoint, int& x, int& y) const;
    math::Vec2 cellOrigin(int x, int y) const;

    void setColor(renderer::Color color) { color_ = color; }
    renderer::Color color() const { return color_; }

    void setPipeline(render::PipelineHandle pipeline) { pipeline_ = pipeline; }

protected:
    void onDraw() override;

private:
    void refreshSize();

    std::shared_ptr<renderer::Texture> texture_;
    std::string texturePath_;
    int columns_ = 1;
    int rows_    = 1;
    math::Vec2 tileSize_{32.f, 32.f};
    bool customTileSize_ = false;
    int width_           = 0;
    int height_          = 0;
    std::vector<int> tiles_;
    renderer::Color color_           = renderer::Color::white();
    render::PipelineHandle pipeline_ = render::kInvalidHandle;
};

}
