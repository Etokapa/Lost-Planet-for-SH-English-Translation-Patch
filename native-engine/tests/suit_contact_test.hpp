#pragma once
#include "campaign.hpp"
#include "enemy_contact.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
namespace lp::test {
inline bool compareSuitContact(std::string line,int& count){
    if(!line.starts_with("suitContact,"))return false;
    auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
    int type,mounted,scenario,hp,recorded,state,rest,vehicleHp;double x,y;
    require(static_cast<bool>(row>>tag>>type>>x>>y>>mounted>>scenario>>hp>>recorded>>state>>rest>>vehicleHp),"Malformed original suit contact row");
    for(int victimId:{0,1}){
        CollisionWorld world;Mission source;source.life=scenario==1?100:1000;source.heat=1000;source.spawn={x,y,0};source.weapons[0].type=source.weapons[1].type=-1;
        MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=scenario!=4;definition.power[0]=scenario==2?0:137;definition.power[1]=911;source.enemies.push_back(definition);
        MissionVehicle vehicle;vehicle.life=1000;vehicle.heat=100;vehicle.position={30000,0,30000};source.vehicles.push_back(vehicle);
        Campaign game;game.reset(source,world);if(victimId){game.enableCoop(world);game.actor(0).player.position=game.actor(0).player.previous={20000,0,20000};}
        auto& victim=game.actor(victimId);victim.player.position=victim.player.previous={x,y,0};victim.health=source.life;victim.damageTaken=19;
        victim.player.yaw=std::atan2(-x,0.)+(scenario==7?3.141592653589793:0);victim.hurtTicks=scenario==5||scenario==6?100:0;
        if(mounted){victim.mountedVehicle=0;game.vehicles[0].owner=victimId;game.vehicles[0].enabled=true;game.vehicles[0].position=game.vehicles[0].previous={x,y,0};}
        auto& enemy=game.enemies[0];enemy.position=enemy.previous={};enemy.action=type==22?903:1103;enemy.dead=scenario==3;for(auto& arm:enemy.suit.arms)arm.ready=false;
        game.tick(world,{},{});
        require(victim.health==hp&&victim.damageTaken==recorded&&game.vehicles[0].health==vehicleHp,"Suit contact health/rank counter/vehicle behavior differs");
        int animation=state==60?34:state==32?28:state==42?29:0;
        // Native also stores ordinary mounted idle/ground state in this field;
        // no original contact means no reaction timer, not a forced state zero.
        require((state==0||victim.hitReactionAction==animation)&&victim.hitReactionTicks==rest*3,"Suit contact directional heavy/death reaction differs");
        Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int i=0;i<2;i++){game.tick(world,{},{});resumed.tick(world,{},{});require(campaignState(game)==campaignState(resumed),"Suit contact checkpoint continuation diverged");}
    }
    ++count;return true;
}
}
