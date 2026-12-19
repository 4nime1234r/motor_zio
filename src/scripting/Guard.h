#pragma once

#include <string>

#include "zio/scripting/Script.h"

namespace zio::scripting
{

enum class ScriptPhase
{
    Start,
    Update,
    Destroy
};

bool runGuarded(Script& script, ScriptPhase phase, float dt, const std::string& name);

}
