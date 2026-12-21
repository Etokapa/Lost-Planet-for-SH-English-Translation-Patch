#include "arena.hpp"
#include <algorithm>
namespace lp {
ArenaSource loadArena(const std::filesystem::path& assets,const Json& manifest){
    ArenaSource result;result.mission=Mission::decode(readBinary(assets/assetByKey(manifest.at("assets"),"mission.jar!/test_battle_1_1.mdt").at("file").get<std::string>()));
    if(result.mission.map!=7)throw std::runtime_error("Original arena is not stage2-3 / stage8Area1");
    bool found=false;for(auto& enemy:result.mission.enemies)if(enemy.type==30){
        if(found)throw std::runtime_error("Arena contains more than one rival spawn");found=true;result.rivalSpawn=enemy.position;result.rivalYaw=(180-enemy.yaw)*3.141592653589793/180;
        // Retain every index: generator parents and post associations refer to
        // original slots. The rival is now an actual independent PlayerState.
        enemy.type=15;enemy.enabled=0;enemy.life=0;
    }
    if(!found)throw std::runtime_error("Original arena rival spawn missing");
    for(const auto& trigger:result.mission.triggers)if(trigger.type==8&&trigger.parameters[0]>0)result.timeLimit=trigger.parameters[0];
    // Campaign failure/death triggers must not run during respawn-based Versus.
    result.mission.triggers.clear();result.mission.events.clear();return result;
}
}
