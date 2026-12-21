#include "campaign.hpp"
#include "queen_ai.hpp"
#include <cmath>
namespace lp {
namespace {constexpr double pi=3.141592653589793;}
void Campaign::orderQueen(EnemyState& enemy){
    auto& queen=enemy.queen;if((ticks-1)%3||queen.visual.motion.substep||queen.active)return;
    if(queen.startCount<=20){
        // ReqAct(600,false) does not restart an already-selected idle action.
        if(enemy.action!=600){enemy.action=600;queen.serialFrame=0;enemy.stateTime=tickSeconds;}
        ++queen.startCount;queen.active=true;return;
    }
    float error=queenWrap(queenBearing(enemy.position,player.position)-static_cast<float>(enemy.yaw*180/pi));
    int choice=0;bool close=false;
    if(error>=-50&&error<=50){
        float x=static_cast<float>(player.position.x)-static_cast<float>(enemy.position.x),z=static_cast<float>(player.position.z)-static_cast<float>(enemy.position.z);
        close=static_cast<float>(std::sqrt(x*x+z*z))<3000.f;
        choice=close?random(100):static_cast<int>(std::fmod(std::abs(static_cast<float>(player.position.x))+std::abs(static_cast<float>(player.position.z)),100.f));
    }
    enemy.action=queenDecision(error,close,choice);enemy.stateTime=tickSeconds;queen.serialFrame=0;queen.active=true;
}
void Campaign::updateQueen(EnemyState& enemy,const CollisionWorld&){
    auto& queen=enemy.queen;auto& visual=queen.visual;auto& motion=visual.motion;
    if(motion.substep==0){
        if((ticks-1)%3)return;int action=enemy.action,frame=queen.serialFrame;
        motion.from=motion.target=enemy.position;visual.fromYaw=visual.targetYaw=enemy.yaw;
        visual.previousPose=motion.pose;visual.previousPoseFrame=motion.poseFrame;
        float degrees=static_cast<float>(enemy.yaw*180/pi);queen.ignoreBullets=action==601;
        auto tracking=[&](int last,float threshold,float gain){if(frame>last)return;
            float target=queenBearing(enemy.position,player.position),error=queenWrap(target-degrees);
            if(error>=-45.f&&error<=45.f)degrees=std::abs(error)<threshold?target:degrees+error*gain/100.f;
        };
        switch(action){
        case 600:degrees=queenWrap(queenBearing(enemy.position,player.position));motion.target.y=0;queen.active=false;motion.pose=0;motion.poseFrame=frame%75;break;
        case 601:
            motion.target={0,100,0};if(frame>=5)queen.showLife=false;
            if(frame==5)cues.push_back({Cue::SourceEffect,22,-1});if(frame>=64)queen.frozen=true;
            if(frame>=71){enemy.removed=true;enemy.definition.enabled=0;queen.active=false;}
            motion.pose=15;motion.poseFrame=frame;break;
        case 602:case 603:case 604:case 605:{
            bool half=action>=604;int last=half?35:23,align=half?40:30,end=half?55:43;
            if(frame<=last)degrees=queenWrap(degrees+((action==602||action==604)?1:-1)*(half?5.f:3.f));
            motion.target={0,100,0};if(frame>=align)degrees=queenWrap(queenBearing(motion.target,player.position));
            if(frame>=end)queen.active=false;motion.pose=action-601;motion.poseFrame=frame;break;}
        case 606:case 607:tracking(36,1.12f,70.f);motion.target={};motion.pose=action==606?7:9;motion.poseFrame=frame;if(frame>=75)queen.active=false;break;
        case 608:case 609:motion.target={0,100,0};motion.pose=action==608?12:13;motion.poseFrame=frame;if(frame>=35)queen.active=false;break;
        case 610:case 611:tracking(26,1.2f,50.f);motion.target={0,-100,0};motion.pose=action==610?6:8;motion.poseFrame=frame;if(frame>=55)queen.active=false;break;
        case 612:case 613:tracking(16,1.2f,50.f);motion.target={};motion.pose=action==612?10:11;motion.poseFrame=frame;if(frame>=35)queen.active=false;break;
        case 614:motion.target={0,100,0};motion.pose=frame<=43?14:5;motion.poseFrame=frame<=43?frame:frame-44;if(frame>=87)queen.active=false;break;
        default:throw std::runtime_error("Unsupported live Queen action");
        }
        visual.targetYaw=degrees*pi/180;++queen.serialFrame;motion.ending=!queen.active;
    }
    double fraction=enemy.removed?1.:(motion.substep+1)/3.;enemy.position=interpolate(motion.from,motion.target,fraction);
    enemy.yaw=fraction>=1?visual.targetYaw:interpolateAngle(visual.fromYaw,visual.targetYaw,fraction);motion.substep=(motion.substep+1)%3;
}
}
