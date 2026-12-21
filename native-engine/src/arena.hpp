#pragma once
#include "campaign.hpp"
namespace lp {
struct ArenaSource {Mission mission;Vec3 rivalSpawn{};double rivalYaw{};int timeLimit{90};};
ArenaSource loadArena(const std::filesystem::path& assets,const Json& manifest);
}
