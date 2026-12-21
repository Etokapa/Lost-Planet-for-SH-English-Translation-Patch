#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <sstream>
#include <stdexcept>
namespace lp::test {
struct SuitArmComparison {
    Campaign game;CollisionWorld empty;int count{},weaponClockFrames{};
    bool compare(std::string line){
        if(line.starts_with("weaponClock,"))return compareWeaponClock(line);
        if(!line.starts_with("suitArm,"))return false;
        auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,sequence,frame,paused,request,enabled,block,fired,sourceAfterFrame;
        std::array<int,2> drawFrames,drawMuzzles,postFrames,postMuzzles,postReady;
        require(static_cast<bool>(row>>tag>>type>>sequence>>frame>>paused>>request>>enabled>>block>>fired>>drawFrames[0]>>drawMuzzles[0]>>drawFrames[1]>>drawMuzzles[1]>>postFrames[0]>>postMuzzles[0]>>postReady[0]>>postFrames[1]>>postMuzzles[1]>>postReady[1]>>sourceAfterFrame),"Malformed original arm clock row");
        if(frame==0){Mission source;source.life=100000;source.heat=1000;source.spawn={0,0,-6000};source.weapons[0].type=source.weapons[1].type=-1;
            MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;definition.yaw=180;source.enemies.push_back(definition);game.reset(source,empty);
            for(auto& arm:game.enemies[0].suit.arms)arm.ready=sequence!=2;}
        require(game.ticks==(sourceAfterFrame-(paused?0:1))*3&&game.armClockTicks==frame*3,"Native source/weapon clocks skipped a frame");
        game.phase=paused?CampaignPhase::Dialogue:CampaignPhase::Playing;
        CollisionWorld world;if(block){CollisionTriangle wall;wall.vertices={Vec3{-10000,-10000,-1000},Vec3{10000,-10000,-1000},Vec3{0,10000,-1000}};wall.expanded=wall.vertices;wall.normal={0,0,4096};wall.minimum={-10000,-10000,-1000};wall.maximum={10000,10000,-1000};world.layers[0].push_back(wall);}
        auto& enemy=game.enemies[0];enemy.definition.enabled=enabled;enemy.action=request?(type==22?903:1103):(type==22?908:1108);enemy.stateTime=0;enemy.suit.motion.ending=false;
        // Match the oracle's isolated request boundary, not a whole-AI run.
        game.projectiles.clear();auto before=game.shotSequence;game.tick(world,{},{});
        require(game.shotSequence-before==static_cast<unsigned>(fired),"Serial suit firing/side readiness differs");
        for(int side=0;side<2;side++){const auto& arm=enemy.suit.arms[side];
            require(arm.framesAfterShot==postFrames[side]&&arm.ready==(postReady[side]!=0)&&arm.muzzle==(postMuzzles[side]!=0),"Post-frame arm clock/latch differs");
            require(arm.drawFrame==drawFrames[side]&&arm.drawMuzzle==(drawMuzzles[side]!=0),"Draw-before-counter muzzle sample differs");}
        Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int substep=0;substep<2;substep++){game.tick(world,{},{});resumed.tick(world,{},{});require(campaignState(game)==campaignState(resumed),"Serial arm mid-frame checkpoint diverged");}
        require(game.ticks==sourceAfterFrame*3&&game.armClockTicks==(frame+1)*3,"Paused weapon clock advanced gameplay or lost time");
        ++count;return true;
    }
    bool compareWeaponClock(std::string line){
        auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int type,mounted,frame,elapsed,ready,muzzle,sourceFrame;
        require(static_cast<bool>(row>>tag>>type>>mounted>>frame>>elapsed>>ready>>muzzle>>sourceFrame),"Malformed original player/vehicle clock row");
        if(frame==0){Mission source;source.life=1000;source.heat=1000;source.weapons[0].type=source.weapons[1].type=-1;
            MissionVehicle vehicle;vehicle.life=1000;vehicle.heat=100;source.vehicles.push_back(vehicle);game.reset(source,empty);game.phase=CampaignPhase::Dialogue;
            if(mounted){game.mountedVehicle=0;game.vehicles[0].owner=0;game.vehicles[0].cooldown={weaponDefinition(type).cadence,weaponDefinition(type).cadence};}
            else game.attackCooldown=weaponDefinition(type).cadence;
            game.effects.spawn(muzzleEffect(type),{});game.effects.spawn(EffectKind::SnowStep,{});}
        Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int i=0;i<3;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});require(campaignState(game)==campaignState(resumed),"Player/vehicle paused clock checkpoint diverged");}
        double cooldown=mounted?game.vehicles[0].cooldown[0]:game.attackCooldown;
        bool visible=std::any_of(game.effects.active.begin(),game.effects.active.end(),[&](const auto& effect){return effect.kind==muzzleEffect(type);});
        require((cooldown<=1e-9)==(ready!=0)&&visible==(muzzle!=0),"Paused player/vehicle readiness or flash differs");
        require(sourceFrame==0&&game.ticks==0&&game.armClockTicks==(frame+1)*3&&elapsed==frame+1,"Weapon pause advanced gameplay or lost source frames");
        require(game.health==1000&&game.heat==1000000&&game.vehicles[0].health==1000&&game.vehicles[0].heat==100000,"Weapon pause changed health/heat");
        auto snow=std::find_if(game.effects.active.begin(),game.effects.active.end(),[](const auto& effect){return effect.kind==EffectKind::SnowStep;});
        require(snow!=game.effects.active.end()&&snow->age==0&&snow->position.y==0,"Weapon clock advanced unrelated particle physics");
        ++weaponClockFrames;return true;
    }
};
}
