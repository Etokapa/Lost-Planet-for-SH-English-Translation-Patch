#include "campaign.hpp"
#include "mantis_ai.hpp"
#include "source_collision.hpp"
#include "anchor_math.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
void Campaign::orderMantis(EnemyState& enemy){
    auto& motion=enemy.mantis.motion;
    if(motion.substep||(!motion.ending&&mantisActionFrames(enemy.action)))return;
    int distance=static_cast<int>(originalPlanarDistance(player.position,enemy.position));
    enemy.action=mantisDecision(distance,distance<=800?random(100):0);
    enemy.stateTime=tickSeconds;enemy.attackHit=false;
}
void Campaign::updateMantis(EnemyState& enemy,const CollisionWorld& world){
    auto& state=enemy.mantis;auto& motion=state.motion;
    if(motion.substep==0){
        int action=enemy.action,frames=mantisActionFrames(action);
        if(!frames)throw std::runtime_error("Unsupported live mantis action");
        int frame=static_cast<int>(std::max(0.,std::floor((enemy.stateTime-tickSeconds)*10+1e-8)))%frames;
        state.previousPose=motion.pose;state.previousPoseFrame=motion.poseFrame;
        motion.from=motion.target=enemy.position;motion.ending=false;
        state.fromYaw=state.targetYaw=enemy.yaw;
        double targetYaw=std::atan2(player.position.x-enemy.position.x,-(player.position.z-enemy.position.z));
        auto ground=[&](){if(auto height=sourceGround(world,motion.target,32767))motion.target.y=*height;};
        if(action==200){
            auto root=enemy.definition.position;
            if(auto height=sourceGround(world,root,32767))root.y=*height;
            auto burst=[&](Vec3 local){double co=std::cos(state.fromYaw),si=std::sin(state.fromYaw);
                effects.spawn(EffectKind::SnowBurst,{root.x+co*local.x+si*local.z,root.y+local.y,root.z+si*local.x-co*local.z});};
            if(frame==0)for(double y:{-100.,200.,400.,600.})burst({-150,y,-100});
            else if(frame==1)burst({150,0,-100});else if(frame==2)burst({-170,200,-100});
            else if(frame==3)burst({170,400,-100});else if(frame==4)burst({-100,600,-100});else burst({100,700,0});
            motion.target=root;motion.target.y-=200*(5-frame);state.targetYaw=targetYaw;
            if(frame==0)motion.from=motion.target; // Newly enabled body starts underground, not on its feet.
            motion.pose=0;
        }else if(action==201){motion.pose=0;}
        else if(action==202||action==204){
            state.targetYaw=action==202?targetYaw:mantisTurn(enemy.yaw,targetYaw);
            auto delta=sourceAnchorMove(sourceAnchorDirection(state.targetYaw,0),action==202?25:80);
            auto step=sourceEnemyStep(motion.from,motion.from,delta,motion.upper,world,mission);
            motion.target=step.position;motion.upper=step.upper;motion.ending=step.wallHit;ground();
            double range=originalPlanarDistance(player.position,motion.target);
            motion.ending|=action==202?range<750:range<800&&(frame==5||frame==11);
            motion.pose=action==202?1:5;
        }else{
            if(action!=210&&frame<10)state.targetYaw=mantisTurn(enemy.yaw,targetYaw);
            ground();
            motion.pose=action==205?3:action==206?4:action==207?6:action==208?7:action==210?8:action==211?10:9;
        }
        motion.poseFrame=frame;motion.ending|=frame>=frames-1;
        if(frame==0){state.previousPose=motion.pose;state.previousPoseFrame=frame;}
    }
    double fraction=(motion.substep+1)/3.;
    enemy.position=interpolate(motion.from,motion.target,fraction);
    enemy.yaw=interpolateAngle(state.fromYaw,state.targetYaw,fraction);
    motion.substep=(motion.substep+1)%3;
    // Asset-backed gameplay uses the authored claws/body, checked separately.
    // Retain a conservative fallback only for fixtures without those tracks.
    double range=originalPlanarDistance(enemy.position,player.position);
    bool attacking=enemy.action==205||enemy.action==206||enemy.action==207||enemy.action==208||enemy.action==211||enemy.action==212;
    if(attacking&&!hitTracks.contains(11)&&!enemy.attackHit&&motion.poseFrame>=10&&motion.poseFrame<20&&
       range<(enemy.action==207||enemy.action==208?1200:950)&&std::abs(player.position.y-enemy.position.y)<700&&
       std::abs(std::remainder(std::atan2(player.position.x-enemy.position.x,-(player.position.z-enemy.position.z))-enemy.yaw,6.283185307179586))<2.199114857512855){
        damagePlayerContact(mountedVehicle>=0?800:enemy.definition.power[0],enemy.position,true);enemy.attackHit=true;
    }
    if(enemy.action==204&&range<500&&!hitTracks.contains(11))damagePlayerContact(mountedVehicle>=0?200:enemy.definition.power[1],enemy.position);
}
}
