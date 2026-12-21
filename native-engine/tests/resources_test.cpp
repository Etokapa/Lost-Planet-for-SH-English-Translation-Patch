#include "campaign.hpp"
#include "campaign_data.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("Supply converted assets");
    std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
    int pickups=0,suits=0;std::map<int,lp::CollisionWorld> worlds;
    for(int number=1;number<=36;number++){
        auto id=lp::missionId(number);auto mission=lp::Mission::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt").at("file").get<std::string>()));
        if(!worlds.contains(mission.map))worlds[mission.map]=lp::CollisionWorld::decode(lp::readBinary(root/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv").at("file").get<std::string>()));
        auto& world=worlds.at(mission.map);lp::Campaign game;game.reset(mission,world);
        auto originalPickups=game.pickups;
        for(auto pickup:originalPickups){
            game.reset(mission,world);game.inventory={lp::WeaponSlot{-1},lp::WeaponSlot{-1}};game.activeSlot=0;game.weaponType=-1;game.rounds=game.magazine=game.grenades=0;
            game.pickups={pickup};game.player.position=pickup.definition.position;
            check(game.pickupOrSwap(),"Actual MDT pickup could not be collected");
            if(pickup.definition.type<4)check(game.weaponType==pickup.definition.type,"Actual MDT weapon type changed");
            else check(game.grenades>0,"Actual MDT grenade pickup contained no ammunition");
            game.reset(mission,world);game.inventory={lp::WeaponSlot{-1},lp::WeaponSlot{-1}};game.activeSlot=0;
            game.weaponType=-1;game.rounds=game.magazine=game.grenades=0;game.pickups={pickup};game.enableCoop(world);
            game.player.position=game.actor(1).player.position=pickup.definition.position;
            check(game.pickupOrSwap()&&!game.pickups[0].enabled&&game.actor(1).pickups[0].enabled,"Actual MDT host pickup consumed guest's independent copy");
            {lp::Campaign::ActorScope guest(game,1);
                check(game.pickupOrSwap(),"Actual MDT guest pickup could not be collected independently");
                if(pickup.definition.type<4)check(game.weaponType==pickup.definition.type,"Actual MDT guest weapon type changed");
                else check(game.grenades>0,"Actual MDT guest grenade pickup contained no ammunition");}
            ++pickups;
        }
        for(size_t i=0;i<mission.vehicles.size();i++){
            game.reset(mission,world);auto& suit=game.vehicles[i];if(!suit.enabled||suit.health<=0||suit.heat<=0)continue;
            // Isolate equipment interaction, not mission combat or progression.
            game.mission.triggers.clear();game.triggerRemaining.clear();game.triggerElapsed.clear();game.areaWaitTicks.clear();for(auto& enemy:game.enemies)enemy.definition.enabled=0;
            game.player.position=suit.position;check(game.mountOrExit()&&game.mountedVehicle>=0,"Actual MDT suit could not be entered");
            int actual=game.mountedVehicle;game.tick(world,{0,0,0,lp::Attack,lp::Grenade});
            check(game.vehicles[actual].missiles[0]==4&&game.vehicles[actual].missiles[1]==5,"Actual MDT suit did not prioritize the primary arm");
            for(int tick=0;tick<32;tick++)game.tick(world,{0,0,0,lp::Grenade});
            check(game.vehicles[actual].missiles[1]==5,"Actual MDT suit firing action ended too early");
            game.tick(world,{0,0,0,lp::Grenade});check(game.vehicles[actual].missiles[1]==4,"Actual MDT suit second arm did not fire after eleven source frames");
            check(game.mountOrExit()&&game.mountedVehicle<0,"Actual MDT suit could not be exited");++suits;
        }
    }
    check(pickups>0&&suits>0,"Campaign equipment coverage is empty");
    std::cout<<pickups<<" actual campaign pickup records (solo and independent co-op copies) and "<<suits<<" usable suit records passed isolated interaction fixtures across 36 missions. Not normal-route acceptance.\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
