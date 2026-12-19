#include "zio/scripting/Lua.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>

#include "internal/Json.h"
#include "scripting/Host.h"
#include "zio/audio/AudioManager.h"
#include "zio/audio/ClipCache.h"
#include "zio/input/InputManager.h"
#include "zio/math/Quaternion.h"
#include "zio/physics3d/World3D.h"
#include "zio/scene3d/Node3D.h"
#include "zio/scripting/Script.h"

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

namespace fs = std::filesystem;

namespace zio::scripting
{

namespace
{

constexpr const char* kNode = "zio.Node";

std::string utf8(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

std::string report(const std::map<std::string, std::string>& paths, const std::string& message, const std::string& context)
{
    for (const auto& [chunk, path] : paths)
    {
        const std::size_t at = message.find(chunk + ":");
        if (at == std::string::npos)
            continue;
        std::size_t end = at + chunk.size() + 1;
        std::string line;
        while (end < message.size() && std::isdigit(static_cast<unsigned char>(message[end])))
            line += message[end++];
        if (line.empty())
            continue;
        const std::string detail = message.substr((std::min)(end + 2, message.size()));
        return path + "(" + line + "): error LUA" + context + ": " + detail;
    }
    return "LUA" + context + ": " + message;
}

float number(lua_State* L, int index, float fallback)
{
    return static_cast<float>(luaL_optnumber(L, index, fallback));
}

math::Vec3 vec3(lua_State* L, int first)
{
    return {static_cast<float>(luaL_checknumber(L, first)), static_cast<float>(luaL_checknumber(L, first + 1)),
            static_cast<float>(luaL_checknumber(L, first + 2))};
}

int push3(lua_State* L, math::Vec3 v)
{
    lua_pushnumber(L, v.x);
    lua_pushnumber(L, v.y);
    lua_pushnumber(L, v.z);
    return 3;
}

void pushNode(lua_State* L, scene3d::Node3D* node)
{
    if (!node)
    {
        lua_pushnil(L);
        return;
    }
    *static_cast<scene3d::Node3D**>(lua_newuserdatauv(L, sizeof(node), 0)) = node;
    luaL_setmetatable(L, kNode);
}

scene3d::Node3D& self(lua_State* L, int index = 1)
{
    return **static_cast<scene3d::Node3D**>(luaL_checkudata(L, index, kNode));
}

scene3d::Node3D* search(scene3d::Node3D& node, const std::string& name)
{
    for (const auto& child : node.children())
    {
        if (child->destroyPending())
            continue;
        if (child->name() == name)
            return child.get();
        if (auto* found = search(*child, name))
            return found;
    }
    return nullptr;
}

const luaL_Reg kNodeMethods[] = {
    {"position", [](lua_State* L) { return push3(L, self(L).position()); }},
    {"setPosition",
     [](lua_State* L) {
         self(L).setPosition(vec3(L, 2));
         return 0;
     }},
    {"move",
     [](lua_State* L) {
         const math::Vec3 by = vec3(L, 2);
         const math::Vec3 at = self(L).position();
         self(L).setPosition({at.x + by.x, at.y + by.y, at.z + by.z});
         return 0;
     }},
    {"rotation",
     [](lua_State* L) {
         const math::Quaternion q = self(L).rotation();
         lua_pushnumber(L, q.x);
         lua_pushnumber(L, q.y);
         lua_pushnumber(L, q.z);
         lua_pushnumber(L, q.w);
         return 4;
     }},
    {"setRotation",
     [](lua_State* L) {
         self(L).setRotation({number(L, 2, 0.f), number(L, 3, 0.f), number(L, 4, 0.f), number(L, 5, 1.f)});
         return 0;
     }},
    {"rotate",
     [](lua_State* L) {
         const math::Quaternion turn = math::Quaternion::fromAxisAngle(vec3(L, 2), static_cast<float>(luaL_checknumber(L, 5)));
         self(L).setRotation(turn * self(L).rotation());
         return 0;
     }},
    {"setEuler",
     [](lua_State* L) {
         self(L).setRotation(math::Quaternion::fromEulerDegrees(vec3(L, 2)));
         return 0;
     }},
    {"scale", [](lua_State* L) { return push3(L, self(L).scale()); }},
    {"setScale",
     [](lua_State* L) {
         self(L).setScale(vec3(L, 2));
         return 0;
     }},
    {"name",
     [](lua_State* L) {
         lua_pushstring(L, self(L).name().c_str());
         return 1;
     }},
    {"setName",
     [](lua_State* L) {
         self(L).setName(luaL_checkstring(L, 2));
         return 0;
     }},
    {"visible",
     [](lua_State* L) {
         lua_pushboolean(L, self(L).isVisible());
         return 1;
     }},
    {"setVisible",
     [](lua_State* L) {
         self(L).setVisible(lua_toboolean(L, 2) != 0);
         return 0;
     }},
    {"create",
     [](lua_State* L) {
         scene3d::Node3D& parent   = self(L);
         const std::string kind    = luaL_optstring(L, 2, "node");
         const std::string newName = luaL_optstring(L, 3, "");
         std::unique_ptr<scene3d::Node3D> node;
         if (kind == "mesh")
             node = std::make_unique<scene3d::MeshNode>();
         else if (kind == "light")
             node = std::make_unique<scene3d::LightNode>();
         else
             node = std::make_unique<scene3d::Node3D>();
         node->setName(newName);
         pushNode(L, parent.addChild(std::move(node)));
         return 1;
     }},
    {"instantiate",
     [](lua_State* L) {
         scene3d::Node3D& parent = self(L);
         auto prefab             = std::make_unique<scene3d::PrefabNode>();
         std::string error;
         if (!prefab->setSource(luaL_checkstring(L, 2), &error))
             return luaL_error(L, "No se pudo instanciar el prefab: %s", error.c_str());
         pushNode(L, parent.addChild(std::move(prefab)));
         return 1;
     }},
    {"destroy",
     [](lua_State* L) {
         self(L).markForDestroy();
         return 0;
     }},
    {"parent",
     [](lua_State* L) {
         pushNode(L, self(L).parent());
         return 1;
     }},
    {"childCount",
     [](lua_State* L) {
         lua_pushinteger(L, static_cast<lua_Integer>(self(L).children().size()));
         return 1;
     }},
    {"child",
     [](lua_State* L) {
         scene3d::Node3D& node   = self(L);
         const lua_Integer index = luaL_checkinteger(L, 2);
         const bool inside       = index >= 1 && static_cast<std::size_t>(index) <= node.children().size();
         pushNode(L, inside ? node.children()[static_cast<std::size_t>(index - 1)].get() : nullptr);
         return 1;
     }},
    {"find",
     [](lua_State* L) {
         scene3d::Node3D& node = self(L);
         pushNode(L, search(node, luaL_checkstring(L, 2)));
         return 1;
     }},
    {"setMesh",
     [](lua_State* L) {
         auto* mesh = dynamic_cast<scene3d::MeshNode*>(&self(L));
         lua_pushboolean(L, mesh && mesh->setMeshSource(luaL_checkstring(L, 2)));
         return 1;
     }},
    {"setTexture",
     [](lua_State* L) {
         if (auto* mesh = dynamic_cast<scene3d::MeshNode*>(&self(L)))
             mesh->setTexturePath(luaL_checkstring(L, 2));
         return 0;
     }},
    {"setColor",
     [](lua_State* L) {
         scene3d::Node3D& node = self(L);
         const renderer::Color color{number(L, 2, 1.f), number(L, 3, 1.f), number(L, 4, 1.f), number(L, 5, 1.f)};
         if (auto* mesh = dynamic_cast<scene3d::MeshNode*>(&node))
             mesh->setColor(color);
         else if (auto* light = dynamic_cast<scene3d::LightNode*>(&node))
             light->setColor(color);
         return 0;
     }},
    {"setLight",
     [](lua_State* L) {
         if (auto* light = dynamic_cast<scene3d::LightNode*>(&self(L)))
         {
             light->setIntensity(number(L, 2, 1.f));
             light->setRange(number(L, 3, 10.f));
         }
         return 0;
     }},
    {nullptr, nullptr}};

int logLine(lua_State* L, const char* prefix)
{
    std::string line = prefix;
    const int count  = lua_gettop(L);
    for (int i = 1; i <= count; ++i)
    {
        std::size_t length = 0;
        const char* text   = luaL_tolstring(L, i, &length);
        line += (i > 1 ? "\t" : "") + std::string(text, length);
        lua_pop(L, 1);
    }
    host::pushLog(std::move(line));
    return 0;
}

int logInfo(lua_State* L) { return logLine(L, ""); }
int logError(lua_State* L) { return logLine(L, "[error] "); }

events::KeyCode keyNamed(lua_State* L, const std::string& name)
{
    static const char* const names[] = {
        "unknown", "escape", "tab", "enter", "backspace", "space", "delete", "insert", "capslock", "home", "end", "pageup",
        "pagedown", "left", "right", "up", "down", "leftshift", "rightshift", "leftctrl", "rightctrl", "leftalt",
        "rightalt", "minus", "equal", "leftbracket", "rightbracket", "backslash", "semicolon", "apostrophe", "grave",
        "comma", "period", "slash", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "f11", "f12", "0", "1",
        "2", "3", "4", "5", "6", "7", "8", "9", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n",
        "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z"};
    std::string wanted = name;
    std::transform(wanted.begin(), wanted.end(), wanted.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (std::size_t i = 1; i < std::size(names); ++i)
        if (wanted == names[i])
            return static_cast<events::KeyCode>(i);
    luaL_error(L, "Tecla desconocida: %s", name.c_str());
    return events::KeyCode::Unknown;
}

const luaL_Reg kInput[] = {
    {"key",
     [](lua_State* L) {
         lua_pushboolean(L, input::InputManager::instance().isKeyDown(keyNamed(L, luaL_checkstring(L, 1))));
         return 1;
     }},
    {"mouse",
     [](lua_State* L) {
         const std::string which = luaL_optstring(L, 1, "left");
         const auto button       = which == "right"    ? events::MouseButton::Right
                                   : which == "middle" ? events::MouseButton::Middle
                                                       : events::MouseButton::Left;
         lua_pushboolean(L, input::InputManager::instance().isMouseButtonDown(button));
         return 1;
     }},
    {"mousePosition",
     [](lua_State* L) {
         const math::Vec2 at = input::InputManager::instance().mousePosition();
         lua_pushnumber(L, at.x);
         lua_pushnumber(L, at.y);
         return 2;
     }},
    {nullptr, nullptr}};

const luaL_Reg kLog[] = {{"info", logInfo}, {"error", logError}, {nullptr, nullptr}};

const luaL_Reg kScene[] = {{"load",
                            [](lua_State* L) {
                                host::requestScene(luaL_checkstring(L, 1));
                                return 0;
                            }},
                           {nullptr, nullptr}};

int startSound(lua_State* L, audio::Category category, bool loop, float pitch)
{
    auto& manager        = audio::AudioManager::instance();
    audio::VoiceHandle id = 0;
    const char* path     = luaL_checkstring(L, 1);
    if (manager.isInitialized())
        if (auto clip = audio::ClipCache::instance().loadSync(path))
        {
            audio::PlayParams params;
            params.volume   = number(L, 2, 1.f);
            params.pitch    = pitch;
            params.loop     = loop;
            params.category = category;
            id              = manager.play(std::move(clip), params);
        }
    lua_pushinteger(L, static_cast<lua_Integer>(id));
    return 1;
}

audio::VoiceHandle voice(lua_State* L) { return static_cast<audio::VoiceHandle>(luaL_checkinteger(L, 1)); }

const luaL_Reg kAudio[] = {
    {"play", [](lua_State* L) { return startSound(L, audio::Category::Sfx, lua_toboolean(L, 4) != 0, number(L, 3, 1.f)); }},
    {"music", [](lua_State* L) { return startSound(L, audio::Category::Music, lua_isnone(L, 3) || lua_toboolean(L, 3), 1.f); }},
    {"stop",
     [](lua_State* L) {
         audio::AudioManager::instance().stop(voice(L));
         return 0;
     }},
    {"playing",
     [](lua_State* L) {
         lua_pushboolean(L, audio::AudioManager::instance().isPlaying(voice(L)));
         return 1;
     }},
    {"volume",
     [](lua_State* L) {
         audio::AudioManager::instance().setVolume(voice(L), number(L, 2, 1.f));
         return 0;
     }},
    {nullptr, nullptr}};

physics3d::World3D& world() { return physics3d::World3D::instance(); }

physics3d::BodyHandle body(lua_State* L, int index = 1)
{
    return static_cast<physics3d::BodyHandle>(luaL_checkinteger(L, index));
}

physics3d::BodyDesc bodyAt(lua_State* L)
{
    const std::string kind = luaL_checkstring(L, 1);
    physics3d::BodyDesc desc;
    desc.type     = kind == "static"      ? physics3d::BodyType::Static
                    : kind == "kinematic" ? physics3d::BodyType::Kinematic
                                          : physics3d::BodyType::Dynamic;
    desc.position = vec3(L, 2);
    return desc;
}

int finishBody(lua_State* L, physics3d::BodyDesc desc, int massIndex)
{
    desc.mass = number(L, massIndex, 1.f);
    lua_pushinteger(L, static_cast<lua_Integer>(world().createBody(desc)));
    return 1;
}

const luaL_Reg kPhysics[] = {
    {"sphere",
     [](lua_State* L) {
         physics3d::BodyDesc desc = bodyAt(L);
         desc.shape               = physics3d::SphereShape{number(L, 5, 0.5f)};
         return finishBody(L, std::move(desc), 6);
     }},
    {"box",
     [](lua_State* L) {
         physics3d::BodyDesc desc = bodyAt(L);
         desc.shape               = physics3d::BoxShape{vec3(L, 5)};
         return finishBody(L, std::move(desc), 8);
     }},
    {"capsule",
     [](lua_State* L) {
         physics3d::BodyDesc desc = bodyAt(L);
         desc.shape               = physics3d::CapsuleShape{number(L, 5, 0.5f), number(L, 6, 0.5f)};
         return finishBody(L, std::move(desc), 7);
     }},
    {"destroy",
     [](lua_State* L) {
         world().destroyBody(body(L));
         return 0;
     }},
    {"position", [](lua_State* L) { return push3(L, world().position(body(L))); }},
    {"setPosition",
     [](lua_State* L) {
         world().setPosition(body(L), vec3(L, 2));
         return 0;
     }},
    {"velocity", [](lua_State* L) { return push3(L, world().linearVelocity(body(L))); }},
    {"setVelocity",
     [](lua_State* L) {
         world().setLinearVelocity(body(L), vec3(L, 2));
         return 0;
     }},
    {"impulse",
     [](lua_State* L) {
         world().applyImpulse(body(L), vec3(L, 2));
         return 0;
     }},
    {"force",
     [](lua_State* L) {
         world().applyForce(body(L), vec3(L, 2));
         return 0;
     }},
    {"gravity", [](lua_State* L) { return push3(L, world().gravity()); }},
    {"setGravity",
     [](lua_State* L) {
         world().setGravity(vec3(L, 1));
         return 0;
     }},
    {"raycast",
     [](lua_State* L) {
         const auto hit = world().raycast(vec3(L, 1), vec3(L, 4), number(L, 7, 100.f));
         if (!hit)
         {
             lua_pushnil(L);
             return 1;
         }
         lua_pushnumber(L, hit->distance);
         push3(L, hit->point);
         lua_pushinteger(L, static_cast<lua_Integer>(hit->body));
         return 5;
     }},
    {"follow",
     [](lua_State* L) {
         scene3d::Node3D& node = self(L, 2);
         if (world().hasBody(body(L)))
         {
             node.setPosition(world().position(body(L)));
             node.setRotation(world().rotation(body(L)));
         }
         return 0;
     }},
    {nullptr, nullptr}};

struct State
{
    lua_State* L = nullptr;
    std::map<std::string, int> classes;
    std::map<std::string, std::string> paths;

    State()
    {
        L = luaL_newstate();
        const luaL_Reg libraries[] = {{LUA_GNAME, luaopen_base},       {LUA_COLIBNAME, luaopen_coroutine},
                                      {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
                                      {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}};
        for (const luaL_Reg& library : libraries)
        {
            luaL_requiref(L, library.name, library.func, 1);
            lua_pop(L, 1);
        }
        for (const char* removed : {"dofile", "loadfile", "load"})
        {
            lua_pushnil(L);
            lua_setglobal(L, removed);
        }
        lua_pushcfunction(L, logInfo);
        lua_setglobal(L, "print");

        luaL_newmetatable(L, kNode);
        lua_newtable(L);
        luaL_setfuncs(L, kNodeMethods, 0);
        lua_setfield(L, -2, "__index");
        lua_pushcfunction(L, [](lua_State* state) {
            lua_pushboolean(state, &self(state, 1) == &self(state, 2));
            return 1;
        });
        lua_setfield(L, -2, "__eq");
        lua_pop(L, 1);

        const std::pair<const char*, const luaL_Reg*> tables[] = {{"input", kInput}, {"log", kLog},        {"scene", kScene},
                                                                  {"audio", kAudio}, {"physics", kPhysics}};
        for (const auto& [name, functions] : tables)
        {
            lua_newtable(L);
            luaL_setfuncs(L, functions, 0);
            lua_setglobal(L, name);
        }
    }

    ~State() { lua_close(L); }

    State(const State&)            = delete;
    State& operator=(const State&) = delete;
};

class LuaScript final : public Script
{
public:
    LuaScript(std::shared_ptr<State> state, std::string name, int classRef) : state_(std::move(state)), name_(std::move(name))
    {
        lua_State* L = state_->L;
        lua_newtable(L);
        lua_newtable(L);
        lua_rawgeti(L, LUA_REGISTRYINDEX, classRef);
        lua_setfield(L, -2, "__index");
        lua_setmetatable(L, -2);
        ref_ = luaL_ref(L, LUA_REGISTRYINDEX);
    }

    ~LuaScript() override { luaL_unref(state_->L, LUA_REGISTRYINDEX, ref_); }

    void onStart() override
    {
        lua_State* L = state_->L;
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref_);
        pushNode(L, &node());
        lua_setfield(L, -2, "node");
        lua_pop(L, 1);
        call("onStart", nullptr);
    }

    void onUpdate(float dt) override { call("onUpdate", &dt); }
    void onDestroy() override { call("onDestroy", nullptr); }

private:
    void call(const char* method, const float* dt)
    {
        if (failed_)
            return;
        lua_State* L = state_->L;
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref_);
        lua_getfield(L, -1, method);
        if (!lua_isfunction(L, -1))
        {
            lua_pop(L, 2);
            return;
        }
        lua_insert(L, -2);
        if (dt)
            lua_pushnumber(L, *dt);
        if (lua_pcall(L, dt ? 2 : 1, 0, 0) != LUA_OK)
        {
            failed_             = true;
            const char* message = lua_tostring(L, -1);
            host::pushLog("[error] " + report(state_->paths, message ? message : "error desconocido",
                                              " en " + std::string(method) + " de " + name_));
            lua_pop(L, 1);
        }
    }

    std::shared_ptr<State> state_;
    std::string name_;
    int ref_     = LUA_NOREF;
    bool failed_ = false;
};

struct Source
{
    std::string name;
    std::string path;
    std::string text;
};

std::string chunkOf(const Source& source) { return source.name + ".lua"; }

int compile(lua_State* L, const Source& source)
{
    const std::string chunk = "@" + chunkOf(source);
    return luaL_loadbufferx(L, source.text.data(), source.text.size(), chunk.c_str(), "t");
}

}

struct LuaRuntime::Impl
{
    std::shared_ptr<State> state;
    std::vector<std::string> names;
};

LuaRuntime::LuaRuntime() : impl_(std::make_unique<Impl>()) {}
LuaRuntime::~LuaRuntime() = default;

LuaRuntime& LuaRuntime::instance()
{
    static LuaRuntime* runtime = new LuaRuntime;
    return *runtime;
}

fs::path LuaRuntime::bundlePath(const fs::path& projectDir) { return projectDir / ".zio" / "lua" / "scripts.zlua"; }

bool LuaRuntime::buildScripts(const fs::path& projectDir, const std::function<void(const std::string&)>& onLine,
                              std::string* error)
{
    const auto fail = [&](const std::string& message) {
        if (error)
            *error = message;
        return false;
    };
    std::error_code ec;
    fs::remove(bundlePath(projectDir), ec);

    State checker;
    std::map<std::string, std::string> seen;
    std::string bundle = "{\"scripts\":[";
    bool ok            = true;
    bool any           = false;
    for (const auto& entry : fs::recursive_directory_iterator(projectDir / "assets" / "scripts", ec))
    {
        if (!entry.is_regular_file() || entry.path().extension() != ".lua")
            continue;
        const Source source{utf8(entry.path().stem()), utf8(fs::relative(entry.path(), projectDir, ec)), {}};
        std::ifstream in(entry.path(), std::ios::binary);
        std::string text(std::istreambuf_iterator<char>(in), {});
        if (!in)
            return fail("No se pudo leer " + source.path);
        if (text.starts_with("\xEF\xBB\xBF"))
            text.erase(0, 3);
        const Source full{source.name, source.path, std::move(text)};
        if (!seen.emplace(full.name, full.path).second)
            return fail("Hay dos scripts de Lua llamados " + full.name + ": " + seen[full.name] + " y " + full.path);
        if (compile(checker.L, full) != LUA_OK)
        {
            const std::map<std::string, std::string> paths{{chunkOf(full), utf8(entry.path())}};
            if (onLine)
                onLine(report(paths, lua_tostring(checker.L, -1), ""));
            ok = false;
        }
        lua_pop(checker.L, 1);
        bundle += std::string(any ? "," : "") + "{\"name\":";
        json::writeString(bundle, full.name);
        bundle += ",\"path\":";
        json::writeString(bundle, full.path);
        bundle += ",\"source\":";
        json::writeString(bundle, full.text);
        bundle += "}";
        any = true;
    }
    if (!ok)
        return fail("Hay errores de sintaxis en los scripts de Lua.");
    bundle += "]}";
    fs::create_directories(bundlePath(projectDir).parent_path(), ec);
    std::ofstream out(bundlePath(projectDir), std::ios::binary | std::ios::trunc);
    out << bundle;
    out.close();
    return out ? true : fail("No se pudieron guardar los scripts de Lua.");
}

bool LuaRuntime::loadScripts(const fs::path& bundle, std::string* error)
{
    std::ifstream in(bundle, std::ios::binary);
    const std::string text(std::istreambuf_iterator<char>(in), {});
    json::Value root;
    std::string problem;
    if (!in || !json::Parser(text).parse(root, problem))
    {
        if (error)
            *error = "No se pudieron leer los scripts de Lua.";
        return false;
    }

    unload();
    const fs::path project = bundle.parent_path().parent_path().parent_path();
    auto state             = std::make_shared<State>();
    bool ok                = true;
    const auto field       = [](const json::Value& value, const char* key) {
        const json::Value* found = value.find(key);
        const auto* string       = found ? std::get_if<std::string>(&found->v) : nullptr;
        return string ? *string : std::string();
    };
    const json::Value* list = root.find("scripts");
    if (const auto* scripts = list ? std::get_if<json::Array>(&list->v) : nullptr)
        for (const json::Value& value : *scripts)
        {
            const Source source{field(value, "name"), field(value, "path"), field(value, "source")};
            const std::string relative = source.path;
            const fs::path file        = project / fs::path(std::u8string(relative.begin(), relative.end()));
            state->paths[chunkOf(source)] = utf8(file);
            std::string failure;
            if (compile(state->L, source) != LUA_OK || lua_pcall(state->L, 0, 1, 0) != LUA_OK)
                failure = report(state->paths, lua_tostring(state->L, -1), "");
            else if (!lua_istable(state->L, -1))
                failure = utf8(file) + "(1): error LUA: el script tiene que terminar devolviendo su tabla (return " +
                          source.name + ")";
            if (!failure.empty())
            {
                lua_pop(state->L, 1);
                host::pushLog("[error] " + failure);
                ok = false;
                continue;
            }
            state->classes[source.name] = luaL_ref(state->L, LUA_REGISTRYINDEX);
            impl_->names.push_back(source.name);
        }

    impl_->state = state;
    Registry::instance().setProvider(
        "lua", [this]() { return impl_->names; },
        [this](const std::string& name) -> std::unique_ptr<Script> {
            if (!impl_->state)
                return nullptr;
            const auto found = impl_->state->classes.find(name);
            if (found == impl_->state->classes.end())
                return nullptr;
            return std::make_unique<LuaScript>(impl_->state, name, found->second);
        });
    Registry::instance().notifyChanged();
    if (!ok && error)
        *error = "Algún script de Lua no se pudo cargar.";
    return ok;
}

void LuaRuntime::unload()
{
    if (!impl_->state)
        return;
    impl_->state.reset();
    impl_->names.clear();
    Registry::instance().removeProvider("lua");
    Registry::instance().notifyChanged();
}

std::vector<std::string> LuaRuntime::scriptNames() const { return impl_->names; }

}
