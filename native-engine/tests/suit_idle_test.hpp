#pragma once
#include "campaign.hpp"
#include "soldier_ai.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
namespace lp::test {
inline bool compareSuitIdle(std::string line,int& poses,int& senses){
    auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
    if(line.starts_with("oldSuitSense,")){
        auto source=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int found,hit,expected,action;float distance,bearing,facing;
        require(static_cast<bool>(row>>tag>>found>>hit>>distance>>bearing>>facing>>expected>>action),"Malformed suit awareness row");
        bool actual=nevecPerception(found!=0,hit!=0,distance,bearing,facing);
        require(actual==(expected!=0)&&action==(actual?1105:1107),"Old-suit awareness differs from untouched dispatch");++senses;return true;
    }
    if(!line.starts_with("suitIdle,"))return false;
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
    int type,frame,look,found,hit,facing,pose,poseFrame,nextLook,moveCount,active,upper,playerPose;double yaw;Vec3 point;
    require(static_cast<bool>(row>>tag>>type>>frame>>look>>found>>hit>>facing>>yaw>>pose>>poseFrame>>nextLook>>moveCount>>active>>point.x>>point.y>>point.z>>upper>>playerPose),"Malformed suit idle row");
    CollisionWorld world;Mission source;source.life=100000;source.heat=1000;source.spawn={10000,100,0};source.weapons[0].type=source.weapons[1].type=-1;
    MissionEnemy definition;definition.type=type;definition.life=1000;definition.enabled=1;source.enemies.push_back(definition);
    Campaign game;game.reset(source,world);game.ticks=300;auto& enemy=game.enemies[0];
    enemy.position=enemy.previous={13,100,-23};game.player.position=game.player.previous={10013,100,-23};game.playerHistory.assign(10,game.player.position);
    constexpr double rad=3.141592653589793/180;enemy.yaw=enemy.previousYaw=facing*rad;enemy.action=type==22?908:1108;
    enemy.soldierLook=look;enemy.soldierAlert=found!=0;enemy.soldierHit=hit!=0;enemy.soldierWalkFrames=5;enemy.stateTime=frame*.1;
    enemy.suit.motion.pose=2;enemy.suit.motion.poseFrame=7;enemy.suit.motion.upper=-100;
    game.tick(world,{},{});
    const auto& motion=enemy.suit.motion;
    require(std::abs(std::remainder(enemy.yaw/rad-yaw,360.))<.0001,"Suit idle/watch facing differs");
    require(motion.pose==pose&&motion.poseFrame==poseFrame&&motion.upper==upper&&motion.ending==!active,"Suit idle/watch pose/end/gravity differs");
    require(enemy.soldierLook==nextLook,"Old-suit watch counter differs");
    require(std::abs(motion.target.x-point.x)<.001&&std::abs(motion.target.y-point.y)<.001&&std::abs(motion.target.z-point.z)<.001,"Stationary suit invented movement/floor snap");
    require(playerPose==(type==22?0:17),"Original global player-pose quirk changed");
    // Native deliberately does not let an unrelated suit overwrite the local
    // or co-op player's animation. Compare the actor-owned behavior only.
    Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
    for(int i=0;i<2;i++){game.tick(world,{},{});resumed.tick(world,{},{});require(campaignState(game)==campaignState(resumed),"Idle/watch mid-step checkpoint diverged");}
    require(std::abs(enemy.soldierWalkFrames-moveCount)<.00001,"Suit walking animation counter differs");
    auto sample=enemy.animation(1);require(sample.first==pose&&std::abs(sample.second-(poseFrame+(type==31?1.:0.)))<.00001,"Idle/watch presentation sample differs");
    ++poses;return true;
}
}
