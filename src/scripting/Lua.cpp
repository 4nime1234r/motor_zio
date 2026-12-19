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

std::uint32_t handle(lua_State* L, int index, std::uint32_t fallback = 0)
{
    return static_cast<std::uint32_t>(luaL_optinteger(L, index, fallback));
}

int pushHandle(lua_State* L, std::uint32_t value)
{
    lua_pushinteger(L, static_cast<lua_Integer>(value));
    return 1;
}

int playExtra(lua_State* L, bool spatial)
{
    auto& manager        = audio::AudioManager::instance();
    audio::VoiceHandle id = 0;
    const char* path     = luaL_checkstring(L, 1);
    audio::PlayParams params;
    if (spatial)
    {
        params.spatial  = true;
        params.position = vec3(L, 2);
    }
    const int first = spatial ? 5 : 2;
    params.volume   = number(L, first, 1.f);
    params.loop     = lua_toboolean(L, first + 1) != 0;
    params.bus      = handle(L, first + 2);
    if (manager.isInitialized())
    {
        if (!spatial)
            id = manager.playStream(path, params);
        else if (auto clip = audio::ClipCache::instance().loadSync(path))
            id = manager.play(std::move(clip), params);
    }
    return pushHandle(L, id);
}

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
    {"pitch",
     [](lua_State* L) {
         audio::AudioManager::instance().setPitch(voice(L), number(L, 2, 1.f));
         return 0;
     }},
    {"playAt", [](lua_State* L) { return playExtra(L, true); }},
    {"stream", [](lua_State* L) { return playExtra(L, false); }},
    {"move",
     [](lua_State* L) {
         audio::AudioManager::instance().setPosition(voice(L), vec3(L, 2));
         return 0;
     }},
    {"listener",
     [](lua_State* L) {
         audio::Listener listener;
         listener.position = vec3(L, 1);
         if (!lua_isnone(L, 4))
             listener.forward = vec3(L, 4);
         if (!lua_isnone(L, 7))
             listener.up = vec3(L, 7);
         audio::AudioManager::instance().setListener(listener);
         return 0;
     }},
    {"categoryVolume",
     [](lua_State* L) {
         const std::string which = luaL_checkstring(L, 1);
         audio::AudioManager::instance().setCategoryVolume(which == "music" ? audio::Category::Music : audio::Category::Sfx,
                                                           number(L, 2, 1.f));
         return 0;
     }},
    {"createBus",
     [](lua_State* L) {
         return pushHandle(L, audio::AudioManager::instance().createBus(luaL_checkstring(L, 1), handle(L, 2)));
     }},
    {"findBus",
     [](lua_State* L) { return pushHandle(L, audio::AudioManager::instance().findBus(luaL_checkstring(L, 1))); }},
    {"busVolume",
     [](lua_State* L) {
         audio::AudioManager::instance().setBusVolume(handle(L, 1), number(L, 2, 1.f));
         return 0;
     }},
    {"busEffect",
     [](lua_State* L) {
         const std::string which  = luaL_checkstring(L, 2);
         const audio::Effect kind = which == "lowpass"    ? audio::Effect::LowPass
                                    : which == "highpass" ? audio::Effect::HighPass
                                                          : audio::Effect::Reverb;
         lua_pushboolean(L, audio::AudioManager::instance().setBusEffect(handle(L, 1), kind, number(L, 3, 1.f)));
         return 1;
     }},
    {"clearBus",
     [](lua_State* L) {
         audio::AudioManager::instance().clearBusEffects(handle(L, 1));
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

void setNumber(lua_State* L, const char* key, lua_Integer value)
{
    lua_pushinteger(L, value);
    lua_setfield(L, -2, key);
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
    {"joint",
     [](lua_State* L) {
         const std::string kind = luaL_checkstring(L, 1);
         physics3d::JointDesc desc;
         desc.type = kind == "distance" ? physics3d::JointType::Distance
                     : kind == "hinge"  ? physics3d::JointType::Hinge
                     : kind == "fixed"  ? physics3d::JointType::Fixed
                                        : physics3d::JointType::Ball;
         desc.a           = body(L, 2);
         desc.b           = body(L, 3);
         desc.worldAnchor = vec3(L, 4);
         if (!lua_isnone(L, 7))
             desc.worldAxis = vec3(L, 7);
         desc.length = number(L, 10, -1.f);
         return pushHandle(L, world().createJoint(desc));
     }},
    {"destroyJoint",
     [](lua_State* L) {
         world().destroyJoint(handle(L, 1));
         return 0;
     }},
    {"angularVelocity", [](lua_State* L) { return push3(L, world().angularVelocity(body(L))); }},
    {"setAngularVelocity",
     [](lua_State* L) {
         world().setAngularVelocity(body(L), vec3(L, 2));
         return 0;
     }},
    {"torque",
     [](lua_State* L) {
         world().applyTorque(body(L), vec3(L, 2));
         return 0;
     }},
    {"impulseAt",
     [](lua_State* L) {
         world().applyImpulseAtPoint(body(L), vec3(L, 2), vec3(L, 5));
         return 0;
     }},
    {"layer",
     [](lua_State* L) {
         world().setLayer(body(L), handle(L, 2), handle(L, 3, 0xFFFFFFFFu));
         return 0;
     }},
    {"setTrigger",
     [](lua_State* L) {
         world().setTrigger(body(L), lua_isnone(L, 2) || lua_toboolean(L, 2));
         return 0;
     }},
    {"overlapping",
     [](lua_State* L) {
         const auto bodies = world().overlapping(body(L));
         lua_createtable(L, static_cast<int>(bodies.size()), 0);
         for (std::size_t i = 0; i < bodies.size(); ++i)
         {
             pushHandle(L, bodies[i]);
             lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
         }
         return 1;
     }},
    {"triggers",
     [](lua_State* L) {
         lua_newtable(L);
         lua_Integer i = 0;
         for (const auto& event : world().triggerEvents())
         {
             lua_newtable(L);
             setNumber(L, "trigger", event.trigger);
             setNumber(L, "other", event.other);
             lua_pushboolean(L, event.entered);
             lua_setfield(L, -2, "entered");
             lua_rawseti(L, -2, ++i);
         }
         return 1;
     }},
    {"contacts",
     [](lua_State* L) {
         lua_newtable(L);
         lua_Integer i = 0;
         for (const auto& contact : world().contacts())
         {
             lua_newtable(L);
             setNumber(L, "a", contact.a);
             setNumber(L, "b", contact.b);
             lua_rawseti(L, -2, ++i);
         }
         return 1;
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
        luaL_openlibs(L);
        lua_getglobal(L, "os");
        lua_pushcfunction(L, [](lua_State* state) -> int {
            return luaL_error(state, "os.exit no esta disponible: cerraria el editor o el juego");
        });
        lua_setfield(L, -2, "exit");
        lua_pop(L, 1);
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

std::string describeValue(lua_State* L, int index)
{
    const int type = lua_type(L, index);
    if (type == LUA_TSTRING)
    {
        std::string text = lua_tostring(L, index);
        return "\"" + (text.size() > 120 ? text.substr(0, 120) + "..." : text) + "\"";
    }
    if (type == LUA_TNUMBER)
    {
        lua_pushvalue(L, index);
        const std::string text = lua_tostring(L, -1);
        lua_pop(L, 1);
        return text;
    }
    if (type == LUA_TBOOLEAN)
        return lua_toboolean(L, index) ? "true" : "false";
    if (type == LUA_TNIL)
        return "nil";
    return lua_typename(L, type);
}

LuaLineHook gHook;
const std::map<std::string, std::string>* gPaths = nullptr;

fs::path sourcePath(const lua_Debug& info)
{
    if (!gPaths || !info.source || info.source[0] != '@')
        return {};
    const auto found = gPaths->find(info.source + 1);
    if (found == gPaths->end())
        return {};
    return fs::path(std::u8string(found->second.begin(), found->second.end()));
}

void inspectStack(lua_State* L, std::vector<LuaFrame>& frames, std::vector<LuaVariable>& variables)
{
    lua_Debug info{};
    for (int level = 0; level < 40 && lua_getstack(L, level, &info); ++level)
    {
        lua_getinfo(L, "nSl", &info);
        if (info.currentline <= 0)
            continue;
        frames.push_back({info.name ? info.name : "?", sourcePath(info), static_cast<std::size_t>(info.currentline)});
    }
    if (!lua_getstack(L, 0, &info))
        return;
    for (int i = 1; i <= 100; ++i)
    {
        const char* name = lua_getlocal(L, &info, i);
        if (!name)
            break;
        if (name[0] != '(')
        {
            variables.push_back({name, describeValue(L, -1), 0});
            if (std::string_view(name) == "self" && lua_istable(L, -1))
            {
                lua_pushnil(L);
                for (int n = 0; n < 100 && lua_next(L, -2); ++n)
                {
                    if (lua_type(L, -2) == LUA_TSTRING)
                        variables.push_back({lua_tostring(L, -2), describeValue(L, -1), 1});
                    lua_pop(L, 1);
                }
                lua_settop(L, lua_gettop(L) - (lua_istable(L, -1) ? 0 : 1));
            }
        }
        lua_pop(L, 1);
    }
}

void lineHook(lua_State* L, lua_Debug* event)
{
    if (!gHook || !lua_getinfo(L, "Sl", event))
        return;
    const fs::path file = sourcePath(*event);
    if (file.empty() || event->currentline <= 0)
        return;
    int depth = 0;
    lua_Debug info{};
    while (lua_getstack(L, depth, &info))
        ++depth;
    gHook(file, static_cast<std::size_t>(event->currentline), depth,
          [L](std::vector<LuaFrame>& frames, std::vector<LuaVariable>& variables) { inspectStack(L, frames, variables); });
}

int runBundled(lua_State* L)
{
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_call(L, 0, 1);
    return 1;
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
    std::vector<Source> sources;
    if (const auto* scripts = list ? std::get_if<json::Array>(&list->v) : nullptr)
        for (const json::Value& value : *scripts)
            sources.push_back({field(value, "name"), field(value, "path"), field(value, "source")});

    const auto fileOf = [&](const Source& source) {
        return project / fs::path(std::u8string(source.path.begin(), source.path.end()));
    };
    lua_getglobal(state->L, "package");
    lua_getfield(state->L, -1, "path");
    const std::string search = utf8(project / "assets" / "scripts") + "/?.lua;" + lua_tostring(state->L, -1);
    lua_pop(state->L, 1);
    lua_pushstring(state->L, search.c_str());
    lua_setfield(state->L, -2, "path");
    lua_getfield(state->L, -1, "preload");
    for (const Source& source : sources)
    {
        state->paths[chunkOf(source)] = utf8(fileOf(source));
        if (compile(state->L, source) == LUA_OK)
        {
            lua_pushcclosure(state->L, runBundled, 1);
            lua_setfield(state->L, -2, source.name.c_str());
        }
        else
            lua_pop(state->L, 1);
    }
    lua_pop(state->L, 2);
    gPaths = &state->paths;
    if (gHook)
        lua_sethook(state->L, lineHook, LUA_MASKLINE, 0);

    for (const Source& source : sources)
    {
        const fs::path file = fileOf(source);
        std::string failure;
        lua_getglobal(state->L, "require");
        lua_pushstring(state->L, source.name.c_str());
        if (lua_pcall(state->L, 1, 1, 0) != LUA_OK)
            failure = report(state->paths, lua_tostring(state->L, -1), "");
        else if (!lua_istable(state->L, -1))
        {
            const bool looksLikeScript = source.text.find(":onUpdate") != std::string::npos ||
                                         source.text.find(":onStart") != std::string::npos;
            if (!looksLikeScript)
            {
                lua_pop(state->L, 1);
                continue;
            }
            failure = utf8(file) + "(1): error LUA: el script tiene que terminar devolviendo su tabla (return " + source.name + ")";
        }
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
    gPaths = nullptr;
    impl_->state.reset();
    impl_->names.clear();
    Registry::instance().removeProvider("lua");
    Registry::instance().notifyChanged();
}

void LuaRuntime::setLineHook(LuaLineHook hook)
{
    gHook = std::move(hook);
    if (impl_->state)
        lua_sethook(impl_->state->L, gHook ? lineHook : nullptr, gHook ? LUA_MASKLINE : 0, 0);
}

std::vector<std::string> LuaRuntime::scriptNames() const { return impl_->names; }

}
