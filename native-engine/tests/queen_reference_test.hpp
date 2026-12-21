#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
#include <sstream>
namespace lp::test {
struct QueenReference {
    int actions{},orders{},damages{},contacts{};std::filesystem::path assets;HitTracks tracks;
    static Vec3 player(int layout){constexpr Vec3 positions[]{{0,0,-4000},{4000,0,0},{-1000,0,3000},{500,0,-2000}};return positions[layout];}
    static Campaign fixture(int layout,int yaw,std::uint64_t seed=2){
        Mission mission;mission.life=1000;mission.heat=1000;mission.spawn=player(layout);MissionEnemy definition;definition.type=20;definition.enabled=1;definition.life=5000;mission.enemies={definition};
        Campaign game;game.reset(mission,CollisionWorld{},seed);auto& enemy=game.enemies[0];enemy.position=enemy.previous={30,500,-40};enemy.yaw=yaw*3.141592653589793/180;return game;
    }
    bool compare(std::string line){
        if(!line.starts_with("queenAction,")&&!line.starts_with("queenOrder,")&&!line.starts_with("queenDamage,")&&!line.starts_with("queenContact,"))return false;
        auto original=line;auto require=[&](bool value,const char* reason){if(!value)throw std::runtime_error(std::string(reason)+": "+original);};
        std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;row>>tag;int action{},frame{},layout{},yaw{},start{21},active{1},nextStart{};std::uint64_t seed{2},rng{};
        if(tag=="queenContact"){
            int pose,mounted,life,suitLife,damage;Vec3 point;require(static_cast<bool>(row>>pose>>frame>>yaw>>mounted>>point.x>>point.y>>point.z>>life>>suitLife>>damage),"Malformed Queen contact");
            if(!tracks.contains(20)){require(!assets.empty(),"Queen contact comparison requires converted assets");tracks.load(assets,readJson(assets/"manifest.json"),20);}
            auto game=fixture(0,yaw);game.hitTracks=tracks;game.player.position=point;game.player.yaw=0;auto& enemy=game.enemies[0];
            constexpr int acts[]{600,602,603,604,605,614,610,606,611,607,612,613,608,609,614,601};enemy.action=acts[pose];enemy.position={0,pose==6||pose==8?-100.:pose==0||pose==7||pose==9||pose==10||pose==11?0.:100.,0};enemy.definition.power[0]=137;enemy.definition.power[1]=73;enemy.dead=pose==15;
            auto& visual=enemy.queen.visual;visual.motion.pose=visual.previousPose=pose;visual.motion.poseFrame=visual.previousPoseFrame=frame;enemy.queen.ignoreBullets=pose==15;
            if(mounted){game.vehicles.push_back({});game.vehicles[0].health=4000;game.vehicles[0].owner=0;game.mountedVehicle=0;}
            game.authoredContact(enemy);require(game.health==life&&(mounted?game.vehicles[0].health:4000)==suitLife&&game.damageTaken==damage,"Original Queen authored contact differs");
            ++contacts;return true;
        }
        if(tag=="queenDamage"){
            int amount,accumulated,flags,life,acc,stagger,down,request,dead,kills,score;
            require(static_cast<bool>(row>>layout>>yaw>>amount>>accumulated>>flags>>life>>acc>>stagger>>down>>request>>dead>>kills>>score),"Malformed Queen damage record");
            auto game=fixture(layout,yaw);auto& enemy=game.enemies[0];enemy.action=600;enemy.accumulatedDamage=accumulated;enemy.queenStaggered=(flags&1)!=0;enemy.queenDown=(flags&2)!=0;
            require(game.damageEnemy(0,amount),"Native Queen rejected original hit");
            require(enemy.health==life&&enemy.accumulatedDamage==acc&&enemy.queenStaggered==(stagger!=0)&&enemy.queenDown==(down!=0)&&enemy.action==(request?request:600)&&enemy.dead==(dead!=0)&&game.kills==kills&&game.score==score,"Original Queen damage/priority differs");
            ++damages;return true;
        }
        if(tag=="queenAction")require(static_cast<bool>(row>>action>>frame>>layout>>yaw),"Malformed Queen action header");
        else {require(static_cast<bool>(row>>layout>>yaw>>start>>active>>seed>>nextStart>>rng>>action),"Malformed Queen order header");frame=active?10:0;}
        Vec3 position;double angle;int pose,poseFrame,nextActive,serial,ignore,enabled,frozen,showLife,sounds;
        require(static_cast<bool>(row>>position.x>>position.y>>position.z>>angle>>pose>>poseFrame>>nextActive>>serial>>ignore>>enabled>>frozen>>showLife>>sounds),"Malformed Queen action result");
        auto game=fixture(layout,yaw,seed);auto& enemy=game.enemies[0];auto& queen=enemy.queen;queen.startCount=start;queen.active=active!=0;queen.serialFrame=frame;
        enemy.action=tag=="queenAction"?action:active?606:600;enemy.dead=enemy.action==601;
        CollisionWorld empty;game.tick(empty,{});int count=0;for(auto cue:game.cues)if(cue.kind==Cue::SourceEffect&&cue.weapon==22)++count;game.cues.clear();
        Campaign resumed;decodeCampaignState(resumed,encodeCampaignState(game));
        for(int step=1;step<3;step++){game.tick(empty,{});resumed.tick(empty,{});require(campaignState(game)==campaignState(resumed),"Queen mid-step checkpoint differs");for(auto cue:game.cues)if(cue.kind==Cue::SourceEffect&&cue.weapon==22)++count;game.cues.clear();}
        auto close=[](double a,double b){return std::abs(a-b)<.001;};
        require(close(enemy.position.x,position.x)&&close(enemy.position.y,position.y)&&close(enemy.position.z,position.z)&&close(enemy.yaw*180/3.141592653589793,angle),"Original Queen position/bearing differs");
        require(queen.visual.motion.pose==pose&&queen.visual.motion.poseFrame==poseFrame&&queen.active==(nextActive!=0)&&queen.serialFrame==serial&&queen.ignoreBullets==(ignore!=0)&&enemy.definition.enabled==enabled&&queen.frozen==(frozen!=0)&&queen.showLife==(showLife!=0)&&count==sounds,"Original Queen frame/pose/event differs");
        if(tag=="queenOrder"){require(enemy.action==action&&queen.startCount==nextStart&&game.rng==rng,"Original Queen decision/startup/RNG differs");++orders;}else ++actions;
        return true;
    }
};
}
