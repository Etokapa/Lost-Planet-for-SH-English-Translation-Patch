#include "campaign.hpp"
#include "source_game_angles.hpp"
#include "player_shot.hpp"
#include "anchor_math.hpp"
#include "source_collision.hpp"
#include <cmath>
namespace lp {
void advanceCpuRivalPose(CpuRivalState& state){
    state.previousPose=state.pose;
    if(state.action==1001){state.pose.action=12;state.pose.frame=state.walkFrames%16;}
    else if(state.action==1004){state.pose.action=22;state.pose.frame=state.frame;}
    else state.pose=cpuRivalMovingPose(state.pose,0,static_cast<float>(state.motionTargetYaw*180/3.141592653589793),0,
        sourceGameBearing(state.motionTarget,state.destination),state.walkFrames,state.motionWalking,false,false);
    state.poseActive=true;if(state.action==1004&&state.frame==0)state.walkFrames=0;
    ++state.walkFrames;++state.frame;
}
CampaignInput Campaign::rivalPilot(const CollisionWorld& world){
    ActorScope scope(*this,1);CampaignInput input;auto& brain=duel.cpu;
    if(health<=0||hitReactionTicks||recoverTicks){brain.remaining=0;brain.action=1001;brain.motionActive=false;return input;}
    bool boundary=brain.clock++%3==0;
    // Order selection precedes DCpuRivalSetColStatus's counter decrements.
    struct Tail {CpuRivalState& state;bool boundary;~Tail(){if(boundary){--state.grenadeDelay;--state.postDelay;if(state.motionActive)advanceCpuRivalPose(state);}}} tail{brain,boundary};
    if(postAction>=0){brain.remaining=0;brain.motionActive=false;return input;}
    if(boundary){brain.motionFrom=brain.motionTarget=brain.motionAttempted=player.position;
        brain.motionFromYaw=brain.motionTargetYaw=player.yaw;brain.motionGrounded=player.grounded;brain.motionWalking=brain.motionBoundary=false;brain.motionActive=true;}
    if(brain.remaining<=0&&boundary){
        brain.frame=0;
        if(brain.action==1004){brain.action=1012;brain.remaining=15;}
        else{
            int choice=random(100);if(!brain.purposeTagged){(void)random(3);brain.purposeTagged=true;}
            const auto& human=actor(0);
            auto camera=playerCamera(human.player.position,human.player.yaw+human.cameraYawOffset,human.aimPitch,human.firstPerson,human.mountedVehicle>=0,world);
            double cameraRange=originalPlanarDistance(player.position,camera.eye);
            brain.action=cpuRivalDecision(choice,brain.postDelay,brain.grenadeDelay,cameraRange);
            brain.destination=human.player.position;brain.post=-1;
            if(choice>=60)brain.purposeTagged=false;
            if(brain.action==1004)brain.grenadeDelay=100;
            if(brain.action==1011){
                brain.postDelay=280;double best=1048575;
                for(size_t i=0;i<posts.size();i++){const auto& object=mission.objects[i];
                    if(object.type!=1||!object.enabled||(posts[i].owner==1&&posts[i].active))continue;
                    double range=originalPlanarDistance(player.position,object.position);
                    if(static_cast<int>(range)<best){best=static_cast<int>(range);brain.destination=object.position;brain.post=static_cast<int>(i);}}
                if(brain.post<0){brain.action=1001;brain.purposeTagged=false;}
            }
            brain.remaining=cpuRivalDuration(brain.action);
        }
    }
    if(brain.remaining<=0)return input;
    if(brain.action==1004){if(boundary)brain.destination=actor(0).player.position;if(brain.remaining==36)input.pressed=Grenade;--brain.remaining;return input;}
    // Move/retreat stop against the live player, although they steer toward
    // the action's stored TagPos. HoMove instead tests that stored position.
    auto rangeTarget=brain.action==1001||brain.action==1012?actor(0).player.position:brain.destination;
    float dx=static_cast<float>(player.position.x)-static_cast<float>(rangeTarget.x),dy=static_cast<float>(player.position.y)-static_cast<float>(rangeTarget.y),dz=static_cast<float>(player.position.z)-static_cast<float>(rangeTarget.z);
    float range=static_cast<float>(std::sqrt(static_cast<double>(dx*dx+dy*dy+dz*dz)));
    bool side=brain.action==1008||brain.action==1009;
    if(boundary&&side&&brain.remaining==cpuRivalDuration(brain.action)){
        float current=static_cast<float>(player.yaw*180/3.141592653589793),target=sourceGameBearing(player.position,brain.destination),error=sourceGameWrap(current-target);
        brain.heading=sourceGameWrap(current-(std::abs(error)<11.2f?error:error/10.f)+(brain.action==1008?90.f:-90.f))*3.141592653589793/180;}
    if(boundary&&!side){float current=static_cast<float>(player.yaw*180/3.141592653589793),target=sourceGameBearing(player.position,brain.destination),error=sourceGameWrap(current-target);
        brain.heading=(current-(std::abs(error)<11.2f?error:error/10.f))*3.141592653589793/180;}
    if(brain.action==1011){
        if(boundary&&range<400&&brain.post>=0){brain.motionTargetYaw=brain.heading;brain.motionGrounded=true;captureCpuPost(brain.post);brain.remaining=0;return input;}
        if(boundary)brain.remaining=6; // No duration limit: retain the post task until arrival/collision.
    }
    double stop=side?300:brain.action==1011?0:500;
    if(boundary){brain.motionTargetYaw=brain.heading;
        if(range>=stop){auto delta=sourceYawOffset({0,0,brain.action==1012?-20.:side?20.:30.},brain.heading);
            auto step=sourceRivalStep(player.position,player.position,delta,brain.enemyUpper,brain.rivalUpper,player.grounded,world,mission);
            brain.motionTarget=step.position;brain.motionAttempted=step.attempted;brain.enemyUpper=step.enemyUpper;brain.rivalUpper=step.rivalUpper;
            brain.motionGrounded=step.grounded;brain.motionBoundary=step.boundary;brain.motionWalking=true;
            if(step.wallHit)brain.remaining=std::min(brain.remaining,3);
        }
        // _RivalMoveAnimComon forces this latch even without a floor.
        if(brain.action!=1001)brain.motionGrounded=true;}
    if(brain.motionWalking)input.forward=brain.action==1012?-200./650:side?200./800:300./800;
    else if(boundary)brain.remaining=std::min(brain.remaining,3);
    --brain.remaining;return input;
}
void Campaign::driveCpuRivalMotion(){
    auto& brain=duel.cpu;int phase=(brain.clock-1)%3;double fraction=(phase+1)/3.;
    player.previous=player.position;player.previousYaw=player.yaw;player.attempted=brain.motionAttempted;
    player.position=interpolate(brain.motionFrom,brain.motionTarget,fraction);player.yaw=interpolateAngle(brain.motionFromYaw,brain.motionTargetYaw,fraction);
    if(phase==2){player.position=brain.motionTarget;player.yaw=brain.motionTargetYaw;player.grounded=brain.motionGrounded;}
    player.velocityY=brain.rivalUpper*10;gravityUpper=brain.rivalUpper;
}
}
