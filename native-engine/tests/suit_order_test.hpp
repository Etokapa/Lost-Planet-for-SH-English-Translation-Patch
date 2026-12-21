#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include <algorithm>
#include <sstream>
#include <stdexcept>
namespace lp::test {
inline bool compareMixedOrders(std::string line,int& count){
    if(!line.starts_with("mixedOrders,"))return false;
    auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int group,layout,firstActive;std::uint64_t seed,rng;
    require(static_cast<bool>(row>>tag>>group>>layout>>firstActive>>seed>>rng),"Malformed original mixed order row");
    static const std::vector<std::vector<int>> groups{{22,31,15},{31,15,22},{15,22,31},{15,15,15,31,22},{31,31,31,31},{22,22,22},{11,22,15},{22,11,31}};
    const auto& types=groups.at(group);std::vector<int> actions(types.size()),history(types.size());
    for(size_t i=0;i<types.size();i++)require(static_cast<bool>(row>>actions[i]>>history[i]),"Incomplete original mixed actor result");
    Mission source;source.life=100000;source.heat=1000;source.spawn={1000,0,-2000};source.weapons[0].type=source.weapons[1].type=-1;
    for(size_t i=0;i<types.size();i++){
        MissionEnemy enemy;enemy.type=types[i];enemy.life=1000;enemy.enabled=1;enemy.movement=11;enemy.yaw=180;
        // The Java probe performs its additions/multiplication as float.
        float x=1000.f+static_cast<float>(i)*(layout==0?100.f:layout==1?500.f:layout==2?700.f:499.99997f);
        enemy.position={x,0,layout==2?-static_cast<double>(i)*250:0};source.enemies.push_back(enemy);
    }
    for(int playerId:{0,1}){
        CollisionWorld empty;Campaign game;game.reset(source,empty,seed);
        if(playerId){game.enableCoop(empty);game.actor(0).player.position=game.actor(0).player.previous={30000,0,30000};game.actor(1).player.position=game.actor(1).player.previous=source.spawn;}
        auto& target=game.actor(playerId);for(int i=0;i<10;i++)target.playerHistory[i]={1000.+i,0,-2000};
        game.ticks=300;
        for(size_t i=0;i<types.size();i++){
            auto& enemy=game.enemies[i];enemy.soldierAlert=true;enemy.shotCooldown=1000;for(auto& arm:enemy.suit.arms)arm.ready=false;
            if(i==0&&firstActive)enemy.action=types[i]==22?903:types[i]==31?1103:types[i]==11?205:717;
        }
        game.tick(empty,{},{});
        for(size_t i=0;i<types.size();i++){
            require(game.enemies[i].action==actions[i],"Mixed actor decision consumed action-phase RNG or moved neighbour position");
            if(history[i]>=0)require(game.enemies[i].soldierAimHistory==history[i],"Mixed actor historical aim RNG differs");
        }
        require(game.rng==rng,"Mixed actor final original RNG state differs");
        Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int i=0;i<6;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});require(campaignState(game)==campaignState(resumed),"Mixed actor mid-step checkpoint continuation differs");}
    }
    ++count;return true;
}
inline bool compareSuitOrder(std::string line,int& orders,int& ranges){
    auto require=[&](bool value,const char* message){if(!value)throw std::runtime_error(std::string(message)+": "+line);};
    if(line.starts_with("planarRange,")){
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;double x,z,expected;
        require(static_cast<bool>(row>>tag>>x>>z>>expected),"Malformed original planar range");
        require(static_cast<float>(originalPlanarDistance({}, {x,0,z}))==static_cast<float>(expected),"Source float/truncated/saturated planar range differs");++ranges;return true;
    }
    if(!line.starts_with("suitOrder,"))return false;
    std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;int defined,layout,prior,requested,forced,action,serial,six,hundred,nine;std::uint64_t seed,rng;
    require(static_cast<bool>(row>>tag>>defined>>layout>>prior>>seed>>requested>>forced>>action>>serial>>rng>>six>>hundred>>nine),"Malformed original suit request row");
    double rootX=layout==1||layout==2?1000:0,rootZ=layout==3?-1000:0;
    Mission source;source.life=100000;source.heat=1000;source.spawn={rootX,0,-(rootZ+2000)};source.weapons[0].type=source.weapons[1].type=-1;
    for(int i=0;i<defined;i++){MissionEnemy enemy;enemy.type=i==0?31:i%2==0?10:15;enemy.life=1000;enemy.enabled=i==0;enemy.yaw=180;
        if(i==0)enemy.position={rootX,0,-rootZ};
        else if(layout==0||(layout==1&&i>=5))enemy.position={30000.+i*10,0,-30000};
        else if(layout==1)enemy.position={rootX+i*100,0,-rootZ};
        else if(layout==2)enemy.position={rootX+500,0,-rootZ};
        else enemy.position={static_cast<double>(499.99997f),0,-(rootZ+.171875)};
        source.enemies.push_back(enemy);}
    for(int playerId:{0,1}){
    CollisionWorld empty;Campaign game;game.reset(source,empty,seed);if(playerId){game.enableCoop(empty);game.actor(0).player.position=game.actor(0).player.previous={30000,0,30000};
        game.actor(1).player.position=game.actor(1).player.previous=source.spawn;game.actor(1).playerHistory.assign(10,source.spawn);}
    game.ticks=300;auto& enemy=game.enemies[0];enemy.action=prior;enemy.stateTime=.7;
    enemy.soldierAlert=true;enemy.suit.motion.ending=true;for(auto& arm:enemy.suit.arms)arm.ready=false;
    game.tick(empty,{},{});
    require(enemy.action==action&&std::abs(enemy.stateTime-(serial*.1+tickSeconds))<1e-8,"Source action request acceptance or serial-frame reset differs");
    require(game.rng==rng,"Source crowd/history RNG order or empty-slot consumption differs");
    require(nine==((action==1102||action==1103)?1:0)&&hundred==(six==0?1:0)&&requested==(serial==0),"Original request fixture invariants changed");
    if(requested&&action!=1100)require(forced!=0,"Original non-walk request unexpectedly unforced");
    Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
    for(int i=0;i<2;i++){game.tick(empty,{},{});resumed.tick(empty,{},{});require(campaignState(game)==campaignState(resumed),"Suit decision mid-motion checkpoint diverged");}
    }
    ++orders;return true;
}
}
