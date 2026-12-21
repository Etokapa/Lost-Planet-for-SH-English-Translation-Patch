#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <sstream>
namespace lp::test {
inline bool compareMantisTurn(std::string line,int& count){
    if(!line.starts_with("mantisTurn,"))return false;
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;double facing,bearing,expected;int frame;
    if(!(row>>tag>>facing>>bearing>>frame>>expected))throw std::runtime_error("Malformed original mantis turning row");
    constexpr double pi=3.141592653589793;CollisionWorld empty;Mission source;source.life=100000;source.heat=1000;
    source.spawn={std::sin(bearing*pi/180)*2000,100,-std::cos(bearing*pi/180)*2000};source.weapons[0].type=source.weapons[1].type=-1;
    MissionEnemy definition;definition.type=11;definition.life=1000;definition.enabled=1;definition.position={0,100,0};source.enemies.push_back(definition);
    Campaign game;game.reset(source,empty);game.ticks=300;game.enemies[0].action=205;game.enemies[0].stateTime=frame*.1;game.enemies[0].yaw=facing*pi/180;
    for(int i=0;i<3;i++)game.tick(empty,{});
    if(std::abs(std::remainder(game.enemies[0].yaw*180/pi-expected,360))>1e-5)throw std::runtime_error("Original mantis turning/snap edge differs: "+line);
    ++count;return true;
}
inline bool compareMantisAction(std::string line,int& count){
    if(!line.starts_with("mantisAction,"))return false;
    auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int action,mode,frame,upper,pose,sample,active,plumes;Vec3 endpoint;
    require(static_cast<bool>(row>>tag>>action>>mode>>frame>>endpoint.x>>endpoint.y>>endpoint.z>>upper>>pose>>sample>>active>>plumes),"Malformed original mantis action row");
    CollisionWorld world;
    if(mode){CollisionTriangle floor;floor.vertices={Vec3{-20000,75.75,-20000},Vec3{20000,75.75,-20000},Vec3{0,75.75,20000}};floor.expanded=floor.vertices;floor.normal={0,4096,0};floor.minimum={-20000,75.75,-20000};floor.maximum={20000,75.75,20000};world.layers[0].push_back(floor);}
    if(mode==2){CollisionTriangle wall;wall.vertices={Vec3{-20000,-20000,-40},Vec3{20000,-20000,-40},Vec3{0,20000,-40}};wall.expanded=wall.vertices;wall.normal={0,0,4096};wall.minimum={-20000,-20000,-40};wall.maximum={20000,20000,-40};world.layers[4].push_back(wall);}
    Mission source;source.life=100000;source.heat=1000;source.footOffset=7;source.spawn={0,100,-4000};source.weapons[0].type=source.weapons[1].type=-1;
    MissionEnemy definition;definition.type=11;definition.life=1000;definition.enabled=1;definition.yaw=180;definition.position={0,100,0};source.enemies.push_back(definition);
    std::vector<Vec3> expected;for(int i=0;i<plumes;i++){Vec3 p;require(static_cast<bool>(row>>p.x>>p.y>>p.z),"Missing original mantis plume");expected.push_back(p);}
    for(int playerId:{0,1}){
        Campaign game;game.reset(source,world);if(playerId){game.enableCoop(world);game.actor(0).player.position=game.actor(0).player.previous={30000,0,30000};game.actor(1).player.position=game.actor(1).player.previous=source.spawn;}
        game.ticks=300;auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.action=action;enemy.stateTime=frame*.1;
        game.tick(world,{},{});Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int i=0;i<2;i++){game.tick(world,{},{});resumed.tick(world,{},{});require(campaignState(game)==campaignState(resumed),"Mantis mid-source checkpoint diverged");}
        const auto& motion=enemy.mantis.motion;
        require(std::abs(enemy.position.x-endpoint.x)<1e-5&&std::abs(enemy.position.y-endpoint.y)<1e-5&&std::abs(enemy.position.z-endpoint.z)<1e-5,"Mantis source collision/height endpoint differs");
        require(motion.upper==upper&&motion.pose==pose&&motion.poseFrame==sample&&motion.ending==!active,"Mantis source pose or action-end sample differs");
        auto display=enemy.animation(1);require(display.first==pose&&std::abs(display.second-sample)<1e-7,"Mantis presentation endpoint differs");
        require(game.effects.emitted[static_cast<size_t>(EffectKind::SnowBurst)]==static_cast<unsigned>(plumes),"Mantis source plume count differs");
        std::vector<Vec3> actual;for(const auto& effect:game.effects.active)if(effect.kind==EffectKind::SnowBurst)actual.push_back(effect.position);
        require(actual.size()==expected.size(),"Missing native mantis plume");
        for(size_t i=0;i<actual.size();i++)require(std::abs(actual[i].x-expected[i].x)<1e-5&&std::abs(actual[i].y-expected[i].y)<1e-5&&std::abs(actual[i].z-expected[i].z)<1e-5,"Mantis plume source origin differs");
    }
    ++count;return true;
}
}
