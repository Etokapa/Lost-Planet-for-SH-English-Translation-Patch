#pragma once
#include "actor_motion.hpp"
namespace lp {
struct SpiderState {
    bool stopped{},alert{},fixedTarget{},ignoreBullets{};
    int stopFrames{},stopCount{},walkCount{},alertFrames{},serialFrame{},surface{10},afterSurface{10},attackHeading{};
    Vec3 target{},generatorPosition{},generatorNormal{},lastMove{},deathSplash{},fromAngles{},angles{};
    ActorPoseMotion visual;
};
struct SpiderOrder {int action;bool alert;int frames;};
inline SpiderOrder spiderOrder(bool home,double playerDistance,bool alert,int frames,int surface=10){
    int action=surface==12?105:home&&playerDistance<200?101:(home&&playerDistance<800)||alert?106:100;
    if(alert)++frames;if(frames>30){alert=false;frames=0;}return {action,alert,frames};
}
// Original decision random is zero, giving an eight-call pause including the
// strict '< ++counter' release. Pause state survives forced 100/106 requests.
inline bool spiderWalkStep(SpiderState& state,bool chase,double realDistance,int range,int serialFrame=-1){
    bool move=chase&&!state.stopped;
    if(!chase&&!state.stopped){state.stopped=true;state.stopFrames=7;state.stopCount=0;}
    if(chase&&realDistance>range)state.stopped=true;
    if(chase&&serialFrame==29)state.stopped=false;
    state.visual.motion.pose=state.stopped?0:1;state.visual.motion.poseFrame=state.stopped?state.stopCount%24:state.walkCount%10;
    if(state.stopped){if(++state.stopCount>state.stopFrames){state.stopped=false;state.walkCount=0;}}
    else ++state.walkCount;
    return move;
}
}
