#pragma once
#include "source_collision.hpp"
#include "state_codec.hpp"
#include <sstream>
#include <cmath>
namespace lp::test {
inline CollisionTriangle jumpFloor(double y){CollisionTriangle t;t.vertices={Vec3{-1000,y,-1000},Vec3{1000,y,-1000},Vec3{0,y,1000}};t.expanded=t.vertices;t.normal={0,4096,0};t.minimum={-1000,y,-1000};t.maximum={1000,y,1000};return t;}
inline CollisionTriangle jumpWall(double x,double normal){CollisionTriangle t;t.vertices={Vec3{x,-1000,-1000},Vec3{x,1000,-1000},Vec3{x,0,1000}};t.expanded=t.vertices;t.normal={normal,0,0};t.minimum={x,-1000,-1000};t.maximum={x,1000,1000};return t;}
inline bool jumpClose(Vec3 a,Vec3 b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)})<.003;}
inline void jumpRequire(bool value,const std::string& message){if(!value)throw std::runtime_error(message);}
struct JumpSequence {Campaign game;CollisionWorld world;int frames{};};
inline bool compareJumpSequence(std::string line,int& frames){
    if(!line.starts_with("jumpSequence,"))return false;auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
    int id,frame,bearing,floor,upper,nextUpper,pose,poseFrame,landing,active,count;Vec3 expected;
    jumpRequire(static_cast<bool>(row>>tag>>id>>frame>>bearing>>floor>>upper>>expected.x>>expected.y>>expected.z>>nextUpper>>pose>>poseFrame>>landing>>active>>count),"Malformed jump sequence row");
    std::vector<Vec3> points;for(int i=0;i<count;i++){Vec3 point;jumpRequire(static_cast<bool>(row>>point.x>>point.y>>point.z),"Truncated jump sequence effects");points.push_back(point);}
    static std::map<int,JumpSequence> runs;auto& run=runs[id];auto& game=run.game;auto& world=run.world;
    if(frame==0){if(floor){auto plane=jumpFloor(floor==2?0:75.75);for(auto& point:plane.vertices){point.x*=20;point.z*=20;}plane.expanded=plane.vertices;plane.minimum.x=plane.minimum.z=-20000;plane.maximum.x=plane.maximum.z=20000;world.layers[0].push_back(plane);}
        constexpr double pi=3.141592653589793;double yaw=bearing*pi/180;Mission mission;mission.life=10000;mission.heat=1000;mission.footOffset=7;mission.spawn={std::sin(yaw)*10000,100,-std::cos(yaw)*10000};mission.weapons[0].type=mission.weapons[1].type=-1;
        MissionEnemy definition;definition.type=22;definition.life=1000;definition.enabled=1;mission.enemies.push_back(definition);game.reset(mission,world);game.ticks=300;game.missionKey="8-1";auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.yaw=enemy.previousYaw=yaw;enemy.action=909;enemy.suit.motion.upper=upper;}
    jumpRequire(frame==run.frames,"Jump sequence source frames are out of order");auto before=game.effects.emitted[static_cast<size_t>(EffectKind::SnowBurst)];game.tick(world,{});auto& enemy=game.enemies[0];
    jumpRequire(jumpClose(enemy.suit.motion.target,expected)&&enemy.suit.motion.upper==nextUpper&&enemy.suit.motion.pose==pose&&enemy.suit.motion.poseFrame==poseFrame&&enemy.suit.landingFrames==landing&&enemy.suit.motion.ending==(active==0),"Serial original jump diverged: "+original);
    jumpRequire(game.effects.emitted[static_cast<size_t>(EffectKind::SnowBurst)]-before==count&&game.effects.active.size()>=points.size(),"Serial jump effect cadence differs");
    for(size_t i=0;i<points.size();i++)jumpRequire(jumpClose(game.effects.active[game.effects.active.size()-points.size()+i].position,points[i]),"Serial jump plume position differs");
    Campaign resumed;restoreCampaignState(resumed,campaignState(game));for(int i=0;i<2;i++){game.tick(world,{});resumed.tick(world,{});jumpRequire(campaignState(game)==campaignState(resumed),"Serial jump mid-step checkpoint diverged");}
    jumpRequire(jumpClose(enemy.position,expected),"Serial jump did not reach original source endpoint");++run.frames;++frames;return true;
}
inline bool compareJumpReference(std::string line,int& wallCases,int& jumpCases){
    bool wallRow=line.starts_with("jumpWall,"),jumpRow=line.starts_with("suitJump,");if(!wallRow&&!jumpRow)return false;
    auto original=line;std::replace(line.begin(),line.end(),',',' ');std::istringstream row(line);std::string tag;
    if(wallRow){
        int mode,upper,boundary,chapter,nextUpper,wallHit,grounded;Vec3 expected;
        jumpRequire(static_cast<bool>(row>>tag>>mode>>upper>>boundary>>chapter>>expected.x>>expected.y>>expected.z>>nextUpper>>wallHit>>grounded),"Malformed jump-wall row");
        CollisionWorld world;if(mode!=1)world.layers[0].push_back(jumpFloor(mode==2||mode==7?75.75:0));
        if(mode==8)world.layers[3].push_back(jumpWall(5,4096));
        else if(mode>=6){auto t=jumpFloor(mode==6?0:80);t.normal={0,-4096,0};world.layers[4].push_back(t);}
        else{if(mode>=3)world.layers[4].push_back(jumpWall(10,-4096));if(mode>=4)world.layers[3].push_back(jumpWall(mode==4?10.25:5,4096));}
        Mission mission;mission.footOffset=7;MissionObject limit;limit.type=6;limit.range=boundary?1:10000;mission.objects.push_back(limit);
        auto step=sourceEnemyJumpStep({0,100,0},{0,100,0},{25,0,0},upper,world,mission,chapter!=0);
        jumpRequire(jumpClose(step.position,expected)&&step.upper==nextUpper&&step.wallHit==(wallHit!=0)&&step.grounded==(grounded!=0),"Original jump wall/ground priority differs: "+original);++wallCases;return true;
    }
    int frame,landing,bearing,upper,floor,wall,boundary,chapter,seedPose,seedFrame,nextUpper,pose,poseFrame,nextLanding,active,count;Vec3 expected;
    jumpRequire(static_cast<bool>(row>>tag>>frame>>landing>>bearing>>upper>>floor>>wall>>boundary>>chapter>>seedPose>>seedFrame>>expected.x>>expected.y>>expected.z>>nextUpper>>pose>>poseFrame>>nextLanding>>active>>count),"Malformed suit-jump row");
    std::vector<Vec3> points;for(int i=0;i<count;i++){Vec3 point;jumpRequire(static_cast<bool>(row>>point.x>>point.y>>point.z),"Truncated jump plume row");points.push_back(point);}
    CollisionWorld world;if(floor)world.layers[0].push_back(jumpFloor(75.75));if(wall)world.layers[4].push_back(jumpWall(10,-4096));
    constexpr double pi=3.141592653589793;double yaw=bearing*pi/180;Mission mission;mission.life=10000;mission.heat=1000;mission.footOffset=7;mission.spawn={std::sin(yaw)*10000,100,-std::cos(yaw)*10000};mission.weapons[0].type=mission.weapons[1].type=-1;
    MissionObject limit;limit.type=6;limit.range=boundary?1:10000;mission.objects.push_back(limit);MissionEnemy definition;definition.type=22;definition.life=1000;definition.enabled=1;mission.enemies.push_back(definition);
    Campaign game;game.reset(mission,world);game.ticks=(100+frame)*3;game.missionKey=chapter?"8-1":"7-1";auto& enemy=game.enemies[0];enemy.position=enemy.previous={0,100,0};enemy.yaw=enemy.previousYaw=yaw;enemy.action=909;enemy.stateTime=frame*.1;enemy.suit.landingFrames=landing;enemy.suit.motion.upper=upper;enemy.suit.motion.pose=seedPose;enemy.suit.motion.poseFrame=seedFrame;
    game.tick(world,{});const auto& motion=enemy.suit.motion;
    if(!jumpClose(motion.target,expected)||motion.upper!=nextUpper||motion.pose!=pose||motion.poseFrame!=poseFrame||enemy.suit.landingFrames!=nextLanding||motion.ending==(active!=0)){
        std::ostringstream error;error<<"Original jump endpoint/pose differs: "<<original<<" native="<<motion.target.x<<','<<motion.target.y<<','<<motion.target.z<<','<<motion.upper<<','<<motion.pose<<','<<motion.poseFrame<<','<<enemy.suit.landingFrames<<','<<!motion.ending;throw std::runtime_error(error.str());}
    jumpRequire(game.effects.active.size()==points.size(),"Jump plume count differs: "+original);
    for(size_t i=0;i<points.size();i++)jumpRequire(game.effects.active[i].kind==EffectKind::SnowBurst&&jumpClose(game.effects.active[i].position,points[i]),"Jump plume position differs: "+original);
    auto emitted=game.effects.emitted;Campaign resumed;restoreCampaignState(resumed,campaignState(game));
    for(int i=0;i<2;i++){game.tick(world,{});resumed.tick(world,{});jumpRequire(campaignState(game)==campaignState(resumed),"Mid-jump checkpoint diverged");jumpRequire(game.effects.emitted==emitted,"Jump repeated plumes inside a source step");}
    jumpRequire(jumpClose(enemy.position,expected),"Jump did not reach its source endpoint in three updates");
    auto presented=enemy.animation(1);jumpRequire(presented.first==pose&&std::abs(presented.second-poseFrame)<1e-7,"Rendered jump pose missed its source endpoint");++jumpCases;return true;
}
}
