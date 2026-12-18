#include "zio/scene2d/SceneIO.h"

#include <charconv>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <memory>
#include <sstream>
#include <utility>
#include <variant>
#include <vector>

#include "internal/Json.h"
#include "zio/renderer/Color.h"
#include "zio/scene2d/Label.h"
#include "zio/scene2d/ParticleEmitter.h"
#include "zio/scene2d/Sprite.h"
#include "zio/scene2d/TileMap.h"

namespace zio::scene2d
{

namespace
{

using namespace json;
using json::kMaxDepth;

void writeVec2(std::string& out, math::Vec2 v)
{
    out += '[';
    writeNumber(out, v.x);
    out += ", ";
    writeNumber(out, v.y);
    out += ']';
}

void writeColor(std::string& out, renderer::Color c)
{
    out += '[';
    writeNumber(out, c.r);
    out += ", ";
    writeNumber(out, c.g);
    out += ", ";
    writeNumber(out, c.b);
    out += ", ";
    writeNumber(out, c.a);
    out += ']';
}

void indent(std::string& out, int level)
{
    out.append(static_cast<std::size_t>(level) * 2, ' ');
}

void writeNode(std::string& out, const Node& node, int level)
{
    const char* type = "Node";
    if (dynamic_cast<const Sprite*>(&node))
        type = "Sprite";
    else if (dynamic_cast<const Label*>(&node))
        type = "Label";
    else if (dynamic_cast<const TileMap*>(&node))
        type = "TileMap";
    else if (dynamic_cast<const ParticleEmitter*>(&node))
        type = "ParticleEmitter";

    const int in = level + 1;
    out += "{\n";
    indent(out, in);
    out += "\"type\": ";
    writeString(out, type);
    out += ",\n";
    indent(out, in);
    out += "\"name\": ";
    writeString(out, node.name());
    out += ",\n";
    indent(out, in);
    out += "\"position\": ";
    writeVec2(out, node.position());
    out += ",\n";
    indent(out, in);
    out += "\"rotation\": ";
    writeNumber(out, node.rotation());
    out += ",\n";
    indent(out, in);
    out += "\"scale\": ";
    writeVec2(out, node.scale());
    out += ",\n";
    indent(out, in);
    out += "\"anchor\": ";
    writeVec2(out, node.anchorPoint());
    out += ",\n";
    indent(out, in);
    out += "\"size\": ";
    writeVec2(out, node.contentSize());
    out += ",\n";
    indent(out, in);
    out += "\"visible\": ";
    out += node.isVisible() ? "true" : "false";
    out += ",\n";
    indent(out, in);
    out += "\"z\": ";
    writeNumber(out, node.localZOrder());

    if (const auto* sprite = dynamic_cast<const Sprite*>(&node))
    {
        out += ",\n";
        indent(out, in);
        out += "\"texture\": ";
        writeString(out, sprite->texturePath());
        out += ",\n";
        indent(out, in);
        out += "\"color\": ";
        writeColor(out, sprite->color());
        if (!sprite->atlasPath().empty())
        {
            out += ",\n";
            indent(out, in);
            out += "\"atlas\": ";
            writeString(out, sprite->atlasPath());
            out += ",\n";
            indent(out, in);
            out += "\"region\": ";
            writeString(out, sprite->regionName());
        }
        if (sprite->sheetColumns() > 1 || sprite->sheetRows() > 1)
        {
            out += ",\n";
            indent(out, in);
            out += "\"sheet\": [";
            writeNumber(out, sprite->sheetColumns());
            out += ", ";
            writeNumber(out, sprite->sheetRows());
            out += ']';
        }
        if (sprite->frame() != 0)
        {
            out += ",\n";
            indent(out, in);
            out += "\"frame\": ";
            writeNumber(out, sprite->frame());
        }
        if (!sprite->animations().empty())
        {
            out += ",\n";
            indent(out, in);
            out += "\"animations\": [";
            bool firstAnim = true;
            for (const SpriteAnimation& a : sprite->animations())
            {
                out += firstAnim ? "" : ", ";
                firstAnim = false;
                out += "{\"name\": ";
                writeString(out, a.name);
                out += ", \"first\": ";
                writeNumber(out, a.firstFrame);
                out += ", \"last\": ";
                writeNumber(out, a.lastFrame);
                out += ", \"fps\": ";
                writeNumber(out, a.fps);
                out += ", \"loop\": ";
                out += a.loop ? "true" : "false";
                out += '}';
            }
            out += ']';
        }
        if (sprite->isPlaying())
        {
            out += ",\n";
            indent(out, in);
            out += "\"animation\": ";
            writeString(out, sprite->currentAnimation());
        }
    }
    else if (const auto* map = dynamic_cast<const TileMap*>(&node))
    {
        out += ",\n";
        indent(out, in);
        out += "\"texture\": ";
        writeString(out, map->texturePath());
        out += ",\n";
        indent(out, in);
        out += "\"tileset\": [";
        writeNumber(out, map->tilesetColumns());
        out += ", ";
        writeNumber(out, map->tilesetRows());
        out += "],\n";
        indent(out, in);
        out += "\"tileSize\": ";
        writeVec2(out, map->tileSize());
        out += ",\n";
        indent(out, in);
        out += "\"map\": [";
        writeNumber(out, map->mapWidth());
        out += ", ";
        writeNumber(out, map->mapHeight());
        out += "],\n";
        indent(out, in);
        out += "\"color\": ";
        writeColor(out, map->color());
        out += ",\n";
        indent(out, in);
        out += "\"tiles\": [";
        const auto& tiles = map->tiles();
        for (std::size_t i = 0; i < tiles.size(); ++i)
        {
            if (i % static_cast<std::size_t>(std::max(1, map->mapWidth())) == 0)
            {
                out += "\n";
                indent(out, in + 1);
            }
            else
                out += ' ';
            writeNumber(out, tiles[i]);
            if (i + 1 < tiles.size())
                out += ',';
        }
        out += '\n';
        indent(out, in);
        out += ']';
    }
    else if (const auto* emitter = dynamic_cast<const ParticleEmitter*>(&node))
    {
        const ParticleSettings& st = emitter->settings();
        out += ",\n";
        indent(out, in);
        out += "\"texture\": ";
        writeString(out, emitter->texturePath());
        out += ",\n";
        indent(out, in);
        out += "\"emitting\": ";
        out += emitter->isEmitting() ? "true" : "false";
        const std::pair<const char*, double> numbers[] = {
            {"rate", st.rate},           {"max", st.maxParticles},   {"lifeMin", st.lifeMin}, {"lifeMax", st.lifeMax},
            {"speedMin", st.speedMin},   {"speedMax", st.speedMax},  {"angle", st.angle},     {"spread", st.spread},
            {"sizeStart", st.sizeStart}, {"sizeEnd", st.sizeEnd},    {"spinMin", st.spinMin}, {"spinMax", st.spinMax},
            {"burst", st.burstCount},
        };
        for (const auto& [key, value] : numbers)
        {
            out += ",\n";
            indent(out, in);
            out += '"';
            out += key;
            out += "\": ";
            writeNumber(out, value);
        }
        out += ",\n";
        indent(out, in);
        out += "\"gravity\": ";
        writeVec2(out, st.gravity);
        out += ",\n";
        indent(out, in);
        out += "\"colorStart\": ";
        writeColor(out, st.colorStart);
        out += ",\n";
        indent(out, in);
        out += "\"colorEnd\": ";
        writeColor(out, st.colorEnd);
        out += ",\n";
        indent(out, in);
        out += "\"localSpace\": ";
        out += st.localSpace ? "true" : "false";
        out += ",\n";
        indent(out, in);
        out += "\"oneShot\": ";
        out += st.oneShot ? "true" : "false";
    }
    else if (const auto* label = dynamic_cast<const Label*>(&node))
    {
        out += ",\n";
        indent(out, in);
        out += "\"text\": ";
        writeString(out, label->text());
        out += ",\n";
        indent(out, in);
        out += "\"font\": ";
        writeString(out, label->fontFamily());
        out += ",\n";
        indent(out, in);
        out += "\"fontSize\": ";
        writeNumber(out, label->fontSizePx());
        out += ",\n";
        indent(out, in);
        out += "\"color\": ";
        writeColor(out, label->color());
    }

    if (!node.children().empty())
    {
        out += ",\n";
        indent(out, in);
        out += "\"children\": [\n";
        bool first = true;
        for (const auto& child : node.children())
        {
            if (!first)
                out += ",\n";
            first = false;
            indent(out, in + 1);
            writeNode(out, *child, in + 1);
        }
        out += '\n';
        indent(out, in);
        out += ']';
    }

    out += '\n';
    indent(out, level);
    out += '}';
}

struct Reader : json::Fields
{

    bool common(const Value& o, Node& node, const std::string& path)
    {
        std::string s;
        double n[4] = {};
        double d    = 0;
        bool b      = false;
        bool has    = false;

        if (!getString(o, "name", path, s, has))
            return false;
        if (has)
            node.setName(s);
        if (!getNumbers(o, "position", path, 2, n, has))
            return false;
        if (has)
            node.setPosition({static_cast<float>(n[0]), static_cast<float>(n[1])});
        if (!getNumber(o, "rotation", path, d, has))
            return false;
        if (has)
            node.setRotation(static_cast<float>(d));
        if (!getNumbers(o, "scale", path, 2, n, has))
            return false;
        if (has)
            node.setScale({static_cast<float>(n[0]), static_cast<float>(n[1])});
        if (!getNumbers(o, "anchor", path, 2, n, has))
            return false;
        if (has)
            node.setAnchorPoint({static_cast<float>(n[0]), static_cast<float>(n[1])});
        if (!getBool(o, "visible", path, b, has))
            return false;
        if (has)
            node.setVisible(b);
        if (!getNumber(o, "z", path, d, has))
            return false;
        if (has)
            node.setLocalZOrder(static_cast<int>(d));
        return true;
    }

    bool applySize(const Value& o, Node& node, const std::string& path)
    {
        double n[2] = {};
        bool has    = false;
        if (!getNumbers(o, "size", path, 2, n, has))
            return false;
        if (has)
            node.setContentSize({static_cast<float>(n[0]), static_cast<float>(n[1])});
        return true;
    }

    bool color(const Value& o, const std::string& path, renderer::Color& out, bool& has)
    {
        double n[4] = {};
        if (!getNumbers(o, "color", path, 4, n, has))
            return false;
        if (has)
            out = {static_cast<float>(n[0]), static_cast<float>(n[1]), static_cast<float>(n[2]),
                   static_cast<float>(n[3])};
        return true;
    }

    bool children(const Value& o, Node& parent, const std::string& path, int depth)
    {
        const Value* f = o.find("children");
        if (!f)
            return true;
        const auto* a = std::get_if<Array>(&f->v);
        if (!a)
            return fail(path, "\"children\" must be an array");
        for (std::size_t i = 0; i < a->size(); ++i)
        {
            auto child = node((*a)[i], path + "/children[" + std::to_string(i) + "]", depth + 1);
            if (!child)
                return false;
            parent.addChild(std::move(child));
        }
        return true;
    }

    std::unique_ptr<Node> node(const Value& o, const std::string& path, int depth)
    {
        if (depth > kMaxDepth)
        {
            fail(path, "nesting too deep");
            return nullptr;
        }
        if (!std::holds_alternative<Object>(o.v))
        {
            fail(path, "a node must be an object");
            return nullptr;
        }
        std::string type = "Node";
        bool has         = false;
        if (!getString(o, "type", path, type, has))
            return nullptr;

        std::unique_ptr<Node> out;
        if (type == "Node")
        {
            out = std::make_unique<Node>();
        }
        else if (type == "Sprite")
        {
            auto sprite = std::make_unique<Sprite>();
            std::string tex;
            if (!getString(o, "texture", path, tex, has))
                return nullptr;
            if (has && !tex.empty())
                sprite->setTexturePath(std::move(tex));
            std::string atlasFile, regionName;
            if (!getString(o, "atlas", path, atlasFile, has) || !getString(o, "region", path, regionName, has))
                return nullptr;
            if (!atlasFile.empty() && !regionName.empty())
                sprite->setAtlasRegion(atlasFile, regionName);
            renderer::Color c = sprite->color();
            if (!color(o, path, c, has))
                return nullptr;
            sprite->setColor(c);
            double sheet[2] = {};
            if (!getNumbers(o, "sheet", path, 2, sheet, has))
                return nullptr;
            if (has)
                sprite->setSheet(static_cast<int>(sheet[0]), static_cast<int>(sheet[1]));
            double frameNumber = 0;
            if (!getNumber(o, "frame", path, frameNumber, has))
                return nullptr;
            if (has)
                sprite->setFrame(static_cast<int>(frameNumber));
            if (const Value* list = o.find("animations"))
            {
                const auto* arr = std::get_if<Array>(&list->v);
                if (!arr)
                    return fail(path, "\"animations\" must be an array"), nullptr;
                for (std::size_t i = 0; i < arr->size(); ++i)
                {
                    const std::string apath = path + "/animations[" + std::to_string(i) + "]";
                    const Value& a          = (*arr)[i];
                    if (!std::holds_alternative<Object>(a.v))
                        return fail(apath, "an animation must be an object"), nullptr;
                    SpriteAnimation anim;
                    double first = 0, last = 0, fps = 10;
                    bool loop = true;
                    if (!getString(a, "name", apath, anim.name, has) || !getNumber(a, "first", apath, first, has) ||
                        !getNumber(a, "last", apath, last, has) || !getNumber(a, "fps", apath, fps, has) ||
                        !getBool(a, "loop", apath, loop, has))
                        return nullptr;
                    anim.firstFrame = static_cast<int>(first);
                    anim.lastFrame  = static_cast<int>(last);
                    anim.fps        = static_cast<float>(fps);
                    anim.loop       = loop;
                    sprite->addAnimation(std::move(anim));
                }
            }
            std::string playName;
            if (!getString(o, "animation", path, playName, has))
                return nullptr;
            if (has && !playName.empty())
                sprite->play(playName);
            out = std::move(sprite);
        }
        else if (type == "TileMap")
        {
            auto map = std::make_unique<TileMap>();
            std::string tex;
            if (!getString(o, "texture", path, tex, has))
                return nullptr;
            double pair[2] = {};
            if (!getNumbers(o, "tileset", path, 2, pair, has))
                return nullptr;
            if (has)
                map->setTileset(static_cast<int>(pair[0]), static_cast<int>(pair[1]));
            if (!getNumbers(o, "tileSize", path, 2, pair, has))
                return nullptr;
            if (has)
                map->setTileSize({static_cast<float>(pair[0]), static_cast<float>(pair[1])});
            if (!tex.empty())
                map->setTexturePath(std::move(tex));
            if (!getNumbers(o, "map", path, 2, pair, has))
                return nullptr;
            if (has)
                map->setMapSize(static_cast<int>(pair[0]), static_cast<int>(pair[1]));
            renderer::Color c = map->color();
            if (!color(o, path, c, has))
                return nullptr;
            map->setColor(c);
            if (const Value* list = o.find("tiles"))
            {
                const auto* arr = std::get_if<Array>(&list->v);
                if (!arr)
                    return fail(path, "\"tiles\" must be an array"), nullptr;
                if (arr->size() != static_cast<std::size_t>(map->mapWidth()) * static_cast<std::size_t>(map->mapHeight()))
                    return fail(path, "\"tiles\" does not match \"map\""), nullptr;
                std::vector<int> values;
                values.reserve(arr->size());
                for (const Value& item : *arr)
                {
                    const double* d = std::get_if<double>(&item.v);
                    if (!d)
                        return fail(path, "\"tiles\" must contain numbers"), nullptr;
                    values.push_back(static_cast<int>(*d));
                }
                map->setTiles(std::move(values));
            }
            out = std::move(map);
        }
        else if (type == "ParticleEmitter")
        {
            auto emitter         = std::make_unique<ParticleEmitter>();
            ParticleSettings& st = emitter->settings();
            std::string tex;
            if (!getString(o, "texture", path, tex, has))
                return nullptr;
            if (!tex.empty())
                emitter->setTexturePath(std::move(tex));
            bool flag = true;
            if (!getBool(o, "emitting", path, flag, has))
                return nullptr;
            if (has)
                emitter->setEmitting(flag);
            double v = 0;
            struct FloatKey
            {
                const char* key;
                float* target;
            };
            const FloatKey floats[] = {
                {"rate", &st.rate},         {"lifeMin", &st.lifeMin},     {"lifeMax", &st.lifeMax},
                {"speedMin", &st.speedMin}, {"speedMax", &st.speedMax},   {"angle", &st.angle},
                {"spread", &st.spread},     {"sizeStart", &st.sizeStart}, {"sizeEnd", &st.sizeEnd},
                {"spinMin", &st.spinMin},   {"spinMax", &st.spinMax},
            };
            for (const FloatKey& k : floats)
            {
                if (!getNumber(o, k.key, path, v, has))
                    return nullptr;
                if (has)
                    *k.target = static_cast<float>(v);
            }
            if (!getNumber(o, "max", path, v, has))
                return nullptr;
            if (has)
                st.maxParticles = static_cast<int>(v);
            if (!getNumber(o, "burst", path, v, has))
                return nullptr;
            if (has)
                st.burstCount = static_cast<int>(v);
            double pair[2] = {};
            if (!getNumbers(o, "gravity", path, 2, pair, has))
                return nullptr;
            if (has)
                st.gravity = {static_cast<float>(pair[0]), static_cast<float>(pair[1])};
            double rgba[4] = {};
            if (!getNumbers(o, "colorStart", path, 4, rgba, has))
                return nullptr;
            if (has)
                st.colorStart = {static_cast<float>(rgba[0]), static_cast<float>(rgba[1]), static_cast<float>(rgba[2]),
                                 static_cast<float>(rgba[3])};
            if (!getNumbers(o, "colorEnd", path, 4, rgba, has))
                return nullptr;
            if (has)
                st.colorEnd = {static_cast<float>(rgba[0]), static_cast<float>(rgba[1]), static_cast<float>(rgba[2]),
                               static_cast<float>(rgba[3])};
            if (!getBool(o, "localSpace", path, flag, has))
                return nullptr;
            if (has)
                st.localSpace = flag;
            if (!getBool(o, "oneShot", path, flag, has))
                return nullptr;
            if (has)
                st.oneShot = flag;
            out = std::move(emitter);
        }
        else if (type == "Label")
        {
            std::string text, font = "Segoe UI";
            double size = 24.0;
            if (!getString(o, "text", path, text, has) || !getString(o, "font", path, font, has) ||
                !getNumber(o, "fontSize", path, size, has))
                return nullptr;
            auto label = std::make_unique<Label>(std::move(text), std::move(font), static_cast<float>(size));
            renderer::Color c = label->color();
            if (!color(o, path, c, has))
                return nullptr;
            label->setColor(c);
            out = std::move(label);
        }
        else
        {
            fail(path, "unknown node type \"" + type + "\"");
            return nullptr;
        }

        if (!common(o, *out, path) || !applySize(o, *out, path) || !children(o, *out, path, depth))
            return nullptr;
        return out;
    }
};

void setError(std::string* error, const std::string& msg)
{
    if (error)
        *error = msg;
}

}

std::string serializeScene(const Node& root)
{
    std::string out = "{\n  \"format\": \"zio.scene2d\",\n  \"version\": 1,\n  \"root\": ";
    writeNode(out, root, 1);
    out += "\n}\n";
    return out;
}

bool saveSceneFile(const Node& root, const std::string& path, std::string* error)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f)
    {
        setError(error, "cannot open \"" + path + "\" for writing");
        return false;
    }
    const std::string text = serializeScene(root);
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!f)
    {
        setError(error, "failed writing \"" + path + "\"");
        return false;
    }
    return true;
}

bool deserializeScene(Node& root, std::string_view json, std::string* error)
{
    if (json.size() >= 3 && static_cast<unsigned char>(json[0]) == 0xEF &&
        static_cast<unsigned char>(json[1]) == 0xBB && static_cast<unsigned char>(json[2]) == 0xBF)
        json.remove_prefix(3);

    Value doc;
    std::string err;
    if (!Parser(json).parse(doc, err))
    {
        setError(error, err);
        return false;
    }

    if (!std::holds_alternative<Object>(doc.v))
    {
        setError(error, "scene file must be a JSON object");
        return false;
    }
    const Value* fmt = doc.find("format");
    const auto* fmtStr = fmt ? std::get_if<std::string>(&fmt->v) : nullptr;
    if (!fmtStr || *fmtStr != "zio.scene2d")
    {
        setError(error, "not a zio.scene2d file (missing or wrong \"format\")");
        return false;
    }
    const Value* ver   = doc.find("version");
    const auto* verNum = ver ? std::get_if<double>(&ver->v) : nullptr;
    if (!verNum || *verNum != 1.0)
    {
        setError(error, "unsupported scene \"version\" (this build reads version 1)");
        return false;
    }
    const Value* rootVal = doc.find("root");
    if (!rootVal)
    {
        setError(error, "missing \"root\"");
        return false;
    }

    Reader reader;
    auto built = reader.node(*rootVal, "root", 0);
    if (!built)
    {
        setError(error, reader.err);
        return false;
    }

    if (dynamic_cast<Sprite*>(built.get()) || dynamic_cast<Label*>(built.get()) || dynamic_cast<TileMap*>(built.get()) ||
        dynamic_cast<ParticleEmitter*>(built.get()))
    {
        setError(error, "root: the root node must be of type \"Node\"");
        return false;
    }

    root.removeAllChildren();
    root.setName(built->name());
    root.setPosition(built->position());
    root.setRotation(built->rotation());
    root.setScale(built->scale());
    root.setAnchorPoint(built->anchorPoint());
    root.setContentSize(built->contentSize());
    root.setVisible(built->isVisible());
    root.setLocalZOrder(built->localZOrder());
    while (!built->children().empty())
        root.addChild(built->removeChild(built->children().front().get()));
    return true;
}

bool loadSceneFile(Node& root, const std::string& path, std::string* error)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
    {
        setError(error, "cannot open \"" + path + "\"");
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    return deserializeScene(root, ss.str(), error);
}

}
