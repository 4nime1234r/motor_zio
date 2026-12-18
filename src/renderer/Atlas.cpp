#include "zio/renderer/Atlas.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "internal/Json.h"
#include "zio/assets/Image.h"
#include "zio/assets/Png.h"

namespace zio::renderer
{

namespace fs = std::filesystem;

namespace
{

void setError(std::string* error, const std::string& message)
{
    if (error)
        *error = message;
}

double number(const json::Value& object, const char* key, double fallback)
{
    if (const json::Value* v = object.find(key))
        if (const double* d = std::get_if<double>(&v->v))
            return *d;
    return fallback;
}

}

const AtlasRegion* TextureAtlas::find(const std::string& name) const
{
    for (const AtlasRegion& region : regions_)
        if (region.name == name)
            return &region;
    return nullptr;
}

bool TextureAtlas::parse(const std::string& text, const std::string& directory, TextureAtlas& out, std::string* error)
{
    json::Value doc;
    std::string err;
    if (!json::Parser(text).parse(doc, err))
    {
        setError(error, err);
        return false;
    }
    const json::Value* format = doc.find("format");
    const auto* formatName    = format ? std::get_if<std::string>(&format->v) : nullptr;
    if (!formatName || *formatName != "zio.atlas")
    {
        setError(error, "no es un archivo zio.atlas");
        return false;
    }
    const json::Value* tex = doc.find("texture");
    const auto* texName    = tex ? std::get_if<std::string>(&tex->v) : nullptr;
    if (!texName || texName->empty())
    {
        setError(error, "falta \"texture\"");
        return false;
    }
    out          = TextureAtlas();
    out.texture_ = directory.empty() ? *texName : (fs::path(directory) / *texName).generic_string();
    out.width_   = static_cast<int>(number(doc, "width", 0));
    out.height_  = static_cast<int>(number(doc, "height", 0));
    const json::Value* list = doc.find("regions");
    const auto* array       = list ? std::get_if<json::Array>(&list->v) : nullptr;
    if (!array)
    {
        setError(error, "falta \"regions\"");
        return false;
    }
    for (const json::Value& item : *array)
    {
        const json::Value* name = item.find("name");
        const auto* nameText    = name ? std::get_if<std::string>(&name->v) : nullptr;
        if (!nameText)
        {
            setError(error, "una region no tiene nombre");
            return false;
        }
        AtlasRegion region;
        region.name = *nameText;
        region.x    = static_cast<int>(number(item, "x", 0));
        region.y    = static_cast<int>(number(item, "y", 0));
        region.w    = static_cast<int>(number(item, "w", 0));
        region.h    = static_cast<int>(number(item, "h", 0));
        out.regions_.push_back(std::move(region));
    }
    return true;
}

std::shared_ptr<TextureAtlas> TextureAtlas::load(const std::string& path, std::string* error)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
    {
        setError(error, "no se puede abrir \"" + path + "\"");
        return nullptr;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    auto atlas = std::make_shared<TextureAtlas>();
    if (!parse(ss.str(), fs::path(path).parent_path().generic_string(), *atlas, error))
        return nullptr;
    return atlas;
}

std::string TextureAtlas::serialize(const std::string& textureFileName) const
{
    std::string out = "{\n  \"format\": \"zio.atlas\",\n  \"version\": 1,\n  \"texture\": ";
    json::writeString(out, textureFileName);
    out += ",\n  \"width\": ";
    json::writeNumber(out, width_);
    out += ",\n  \"height\": ";
    json::writeNumber(out, height_);
    out += ",\n  \"regions\": [\n";
    for (std::size_t i = 0; i < regions_.size(); ++i)
    {
        const AtlasRegion& r = regions_[i];
        out += "    {\"name\": ";
        json::writeString(out, r.name);
        out += ", \"x\": ";
        json::writeNumber(out, r.x);
        out += ", \"y\": ";
        json::writeNumber(out, r.y);
        out += ", \"w\": ";
        json::writeNumber(out, r.w);
        out += ", \"h\": ";
        json::writeNumber(out, r.h);
        out += i + 1 < regions_.size() ? "},\n" : "}\n";
    }
    out += "  ]\n}\n";
    return out;
}

bool packAtlas(const std::vector<std::string>& images, const std::string& outputBase, const AtlasPackOptions& options,
               std::string* error)
{
    struct Item
    {
        std::string name;
        assets::Image image;
        int x = 0;
        int y = 0;
    };
    std::vector<Item> items;
    for (const std::string& path : images)
    {
        auto image = assets::decodeImageFile(path);
        if (!image)
        {
            setError(error, "no se puede leer la imagen \"" + path + "\"");
            return false;
        }
        items.push_back({fs::path(path).stem().string(), std::move(*image), 0, 0});
    }
    if (items.empty())
    {
        setError(error, "no hay imagenes que empaquetar");
        return false;
    }

    std::vector<std::size_t> order(items.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::sort(order.begin(), order.end(),
              [&](std::size_t a, std::size_t b) { return items[a].image.height > items[b].image.height; });

    const int pad  = std::max(0, options.padding);
    int atlasWidth = 64;
    int usedHeight = 0;
    bool placed    = false;
    while (atlasWidth <= options.maxSize && !placed)
    {
        int x = 0, y = 0, rowHeight = 0;
        placed = true;
        for (std::size_t index : order)
        {
            Item& item  = items[index];
            const int w = static_cast<int>(item.image.width) + pad;
            const int h = static_cast<int>(item.image.height) + pad;
            if (w > atlasWidth)
            {
                placed = false;
                break;
            }
            if (x + w > atlasWidth)
            {
                x = 0;
                y += rowHeight;
                rowHeight = 0;
            }
            item.x = x;
            item.y = y;
            x += w;
            rowHeight = std::max(rowHeight, h);
        }
        if (placed)
        {
            usedHeight = 0;
            for (const Item& item : items)
                usedHeight = std::max(usedHeight, item.y + static_cast<int>(item.image.height));
            if (usedHeight > options.maxSize)
                placed = false;
        }
        if (!placed)
            atlasWidth *= 2;
    }
    if (!placed)
    {
        setError(error, "las imagenes no caben en el tamano maximo del atlas");
        return false;
    }

    int atlasHeight = 1;
    while (atlasHeight < usedHeight)
        atlasHeight *= 2;

    assets::Image atlasImage;
    atlasImage.width  = static_cast<std::uint32_t>(atlasWidth);
    atlasImage.height = static_cast<std::uint32_t>(atlasHeight);
    atlasImage.pixelsRgba8.assign(static_cast<std::size_t>(atlasWidth) * atlasHeight * 4, 0);

    TextureAtlas atlas;
    atlas.setSize(atlasWidth, atlasHeight);
    for (const Item& item : items)
    {
        for (std::uint32_t row = 0; row < item.image.height; ++row)
        {
            std::uint8_t* dst = atlasImage.pixelsRgba8.data() +
                                (static_cast<std::size_t>(item.y + static_cast<int>(row)) * atlasWidth + item.x) * 4;
            const std::uint8_t* src = item.image.pixelsRgba8.data() + static_cast<std::size_t>(row) * item.image.width * 4;
            std::memcpy(dst, src, static_cast<std::size_t>(item.image.width) * 4);
        }
        atlas.addRegion({item.name, item.x, item.y, static_cast<int>(item.image.width), static_cast<int>(item.image.height)});
    }

    const std::string pngPath   = outputBase + ".png";
    const std::string atlasPath = outputBase + ".zatlas";
    if (!assets::savePng(atlasImage, pngPath))
    {
        setError(error, "no se puede escribir \"" + pngPath + "\"");
        return false;
    }
    std::ofstream f(atlasPath, std::ios::binary | std::ios::trunc);
    const std::string text = atlas.serialize(fs::path(pngPath).filename().string());
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!f)
    {
        setError(error, "no se puede escribir \"" + atlasPath + "\"");
        return false;
    }
    return true;
}

}
