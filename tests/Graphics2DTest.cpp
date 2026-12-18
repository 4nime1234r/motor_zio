#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

#include "zio/assets/Image.h"
#include "zio/assets/Png.h"
#include "zio/renderer/Atlas.h"
#include "zio/scene2d/Node.h"
#include "zio/scene2d/ParticleEmitter.h"
#include "zio/scene2d/SceneIO.h"
#include "zio/scene2d/Sprite.h"
#include "zio/scene2d/TileMap.h"

using namespace zio;
using namespace zio::scene2d;
namespace fs = std::filesystem;

namespace
{

int failures = 0;

void check(bool condition, const char* name)
{
    std::printf("%s %s\n", condition ? "[ok]  " : "[FALLO]", name);
    if (!condition)
        ++failures;
}

assets::Image solid(int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b)
{
    assets::Image image;
    image.width  = static_cast<std::uint32_t>(w);
    image.height = static_cast<std::uint32_t>(h);
    image.pixelsRgba8.resize(static_cast<std::size_t>(w) * h * 4);
    for (std::size_t i = 0; i < image.pixelsRgba8.size(); i += 4)
    {
        image.pixelsRgba8[i]     = r;
        image.pixelsRgba8[i + 1] = g;
        image.pixelsRgba8[i + 2] = b;
        image.pixelsRgba8[i + 3] = 255;
    }
    return image;
}

}

int main()
{
    TileMap map;
    map.setTileset(4, 2);
    map.setTileSize({16.f, 16.f});
    map.setMapSize(5, 3);
    check(map.mapWidth() == 5 && map.mapHeight() == 3, "el mapa tiene el tamano pedido");
    check(map.tile(2, 1) == -1, "las celdas empiezan vacias");
    map.setTile(2, 1, 6);
    map.setTile(9, 9, 3);
    check(map.tile(2, 1) == 6 && map.tile(9, 9) == -1, "setTile respeta los limites");
    map.setMapSize(7, 4);
    check(map.tile(2, 1) == 6, "cambiar el tamano conserva las celdas");
    check(map.contentSize().x == 7 * 16.f && map.contentSize().y == 4 * 16.f, "el tamano del nodo sigue al mapa");
    int cx = 0, cy = 0;
    check(map.cellAt({34.f, 20.f}, cx, cy) && cx == 2 && cy == 1, "cellAt convierte un punto a celda");
    check(!map.cellAt({-1.f, 0.f}, cx, cy), "cellAt fuera del mapa devuelve falso");

    Node root;
    auto* placed = root.addChild<TileMap>();
    placed->setName("suelo");
    placed->setTileset(4, 2);
    placed->setTileSize({16.f, 16.f});
    placed->setMapSize(3, 2);
    placed->setTile(0, 0, 1);
    placed->setTile(2, 1, 7);

    auto* fire = root.addChild<ParticleEmitter>();
    fire->setName("fuego");
    fire->settings().rate         = 120.f;
    fire->settings().maxParticles = 40;
    fire->settings().gravity      = {0.f, 30.f};
    fire->settings().oneShot      = false;

    const std::string text = serializeScene(root);
    Node loaded;
    std::string error;
    check(deserializeScene(loaded, text, &error), "la escena con mosaicos y particulas se lee");
    check(loaded.children().size() == 2, "dos hijos tras leer");
    if (loaded.children().size() == 2)
    {
        const auto* back = dynamic_cast<const TileMap*>(loaded.children()[0].get());
        check(back && back->mapWidth() == 3 && back->mapHeight() == 2 && back->tile(2, 1) == 7 && back->tile(0, 0) == 1,
              "el mapa conserva sus celdas");
        check(back && back->tilesetColumns() == 4 && back->tileSize().x == 16.f, "el mapa conserva el tileset");
        const auto* emitter = dynamic_cast<const ParticleEmitter*>(loaded.children()[1].get());
        check(emitter && emitter->settings().maxParticles == 40 && emitter->settings().gravity.y == 30.f &&
                  emitter->settings().rate == 120.f,
              "el emisor conserva su configuracion");
    }
    check(!deserializeScene(loaded, R"({"format":"zio.scene2d","version":1,"root":{"type":"TileMap","map":[2,2],"tiles":[1]}})",
                            &error),
          "un mapa con celdas de menos da error");

    ParticleEmitter emitter;
    emitter.seed(7);
    emitter.settings().rate         = 100.f;
    emitter.settings().maxParticles = 25;
    emitter.settings().lifeMin      = 1.f;
    emitter.settings().lifeMax      = 1.f;
    for (int i = 0; i < 30; ++i)
        emitter.update(0.05f);
    check(emitter.particleCount() > 0 && emitter.particleCount() <= 25, "el emisor crea particulas sin pasar el maximo");
    emitter.setEmitting(false);
    for (int i = 0; i < 40; ++i)
        emitter.update(0.05f);
    check(emitter.particleCount() == 0, "las particulas mueren al acabar su vida");

    ParticleEmitter shot;
    shot.settings().oneShot    = true;
    shot.settings().burstCount = 10;
    shot.update(0.016f);
    shot.update(0.016f);
    check(shot.particleCount() == 10, "una rafaga se emite una sola vez");
    shot.burst(5);
    check(shot.particleCount() == 15, "burst anade particulas");

    const fs::path dir = fs::temp_directory_path() / "zio_graphics2d_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    assets::savePng(solid(10, 6, 255, 0, 0), (dir / "rojo.png").string());
    assets::savePng(solid(8, 8, 0, 255, 0), (dir / "verde.png").string());
    assets::savePng(solid(4, 12, 0, 0, 255), (dir / "azul.png").string());
    auto reread = assets::decodeImageFile((dir / "rojo.png").string());
    check(reread && reread->width == 10 && reread->height == 6 && reread->pixelsRgba8[0] == 255 &&
              reread->pixelsRgba8[1] == 0,
          "el PNG guardado se vuelve a leer igual");

    std::string packError;
    const bool packed = renderer::packAtlas({(dir / "rojo.png").string(), (dir / "verde.png").string(), (dir / "azul.png").string()},
                                            (dir / "atlas").string(), {}, &packError);
    check(packed, "el atlas se empaqueta");
    if (packed)
    {
        auto atlas = renderer::TextureAtlas::load((dir / "atlas.zatlas").string(), &packError);
        check(atlas && atlas->regions().size() == 3, "el atlas tiene tres regiones");
        if (atlas)
        {
            const renderer::AtlasRegion* red = atlas->find("rojo");
            check(red && red->w == 10 && red->h == 6, "la region conserva el tamano");
            bool overlap = false;
            for (const auto& a : atlas->regions())
                for (const auto& b : atlas->regions())
                    if (&a != &b && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h)
                        overlap = true;
            check(!overlap, "las regiones no se pisan");
            auto image = assets::decodeImageFile(atlas->texturePath());
            if (image && red)
            {
                const std::size_t at = (static_cast<std::size_t>(red->y) * image->width + red->x) * 4;
                check(image->pixelsRgba8[at] == 255 && image->pixelsRgba8[at + 1] == 0, "el pixel de la region es el original");
            }
            else
                check(false, "la imagen del atlas se lee");
        }

        Sprite sprite;
        sprite.setAtlasRegion((dir / "atlas.zatlas").string(), "verde");
        check(sprite.hasRegion() && sprite.regionName() == "verde", "el sprite usa la region");
        check(sprite.contentSize().x == 8.f && sprite.contentSize().y == 8.f, "el sprite toma el tamano de la region");
    }
    fs::remove_all(dir);

    std::printf("%s\n", failures == 0 ? "TODO OK" : "HAY FALLOS");
    return failures == 0 ? 0 : 1;
}
