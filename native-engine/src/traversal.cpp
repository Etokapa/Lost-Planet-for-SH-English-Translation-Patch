#include "campaign.hpp"
#include "anchor_math.hpp"
#include "anchor_physics.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
void Campaign::beginAnchor(const CollisionWorld& world){
    chargeTicks=0;
    anchorAim.pitch=playerRelativePitch;anchorAim.yaw=playerRelativeYaw;
    (void)world;anchorHead=player.position;anchorHead.y+=150;previousAnchorHead=anchorHead;
    anchorLaunch=anchorHead;anchorYaw=player.yaw+cameraYawOffset;anchorPitch=aimPitch;
    anchorDirection=sourceAnchorDirection(anchorYaw,anchorPitch);anchorStep={};anchorStepTarget=anchorHead;anchorStepEndsFlight=anchorStepHooks=false;
    player.attempted=player.position;
    player.velocityY=-1000; // Source gravity saturates at -100 even on ground.
    vehicleVerticalTicks=0; // Discard an old common-height plan during traversal.
    anchorTicks=1;anchorPhaseTicks=0;anchorTravel=0;anchorConnected=false;anchorPhase=AnchorPhase::Windup;
}
void Campaign::driveAnchor(const CollisionWorld& world){
    player.previous=player.position;player.previousYaw=player.yaw;previousAnchorHead=anchorHead;++anchorTicks;++anchorPhaseTicks;
    bool firingPose=anchorPhase==AnchorPhase::Windup||anchorPhase==AnchorPhase::Extending||anchorPhase==AnchorPhase::Retracting||anchorPhase==AnchorPhase::Recovering;
    if(firingPose&&(anchorTicks-2)%3==0){
        constexpr double degrees=180/3.141592653589793;
        float body=sourceGameWrap(static_cast<float>(std::remainder(player.yaw*degrees,360.))),aim=sourceGameWrap(static_cast<float>(std::remainder((player.yaw+cameraYawOffset)*degrees,360.)));
        anchorAim=sourceAnchorAimPose(anchorAim,0,body,static_cast<float>(-aimPitch*degrees),aim);
        playerRelativePitch=anchorAim.pitch;playerRelativeYaw=anchorAim.yaw;
    }
    auto state=[&](AnchorPhase phase){anchorPhase=phase;anchorPhaseTicks=0;};
    auto finish=[&](){anchorTicks=0;anchorConnected=false;state(AnchorPhase::Idle);};
    if(anchorPhase==AnchorPhase::Windup){if(anchorPhaseTicks>=9)state(AnchorPhase::Extending);return;}
    if(anchorPhase==AnchorPhase::Extending){
        // Plan an original 100-ms endpoint, then advance through three genuine
        // 30-Hz poses. Reach is measured from the feet, not the raised launch point.
        if((anchorPhaseTicks-1)%3==0){int distance=sourceAnchorDistance(anchorHead,player.position);
            anchorStepEndsFlight=static_cast<std::int64_t>(distance)+400>1000;anchorStep=sourceAnchorMove(anchorDirection,anchorStepEndsFlight?1000-distance:400);anchorStepHooks=false;
            Vec3 to{anchorHead.x+anchorStep.x,anchorHead.y+anchorStep.y,anchorHead.z+anchorStep.z};
            auto ground=sourceCollision(world,anchorHead,to,0),wall=sourceCollision(world,anchorHead,to,2);
            // DriveAnchor queries GROUND first. A visible hit must be strictly
            // closer after Java integer truncation; ground wins equal distance.
            if(wall&&(!ground||static_cast<int>(wall->distance)<static_cast<int>(ground->distance))){
                anchorTarget=wall->position;anchorStep={anchorTarget.x-anchorHead.x,anchorTarget.y-anchorHead.y,anchorTarget.z-anchorHead.z};anchorStepHooks=true;}
            anchorStepTarget={anchorHead.x+anchorStep.x,anchorHead.y+anchorStep.y,anchorHead.z+anchorStep.z};}
        Vec3 next{anchorHead.x+anchorStep.x/3,anchorHead.y+anchorStep.y/3,anchorHead.z+anchorStep.z/3};
        // Ground can occlude a wall hit, but DriveAnchor still advances the
        // head to AnPos. Ground/actors never become hook targets.
        anchorHead=next;anchorTravel=sourceAnchorDistance(anchorHead,player.position);
        if(anchorPhaseTicks%3==0){anchorHead=anchorStepTarget;if(anchorStepHooks){anchorHead=anchorTarget;anchorConnected=true;state(AnchorPhase::Pulling);}
            else if(anchorStepEndsFlight)state(AnchorPhase::Retracting);}return;
    }
    if(anchorPhase==AnchorPhase::Retracting){
        if((anchorPhaseTicks-1)%3==0){anchorStepEndsFlight=sourceAnchorDistance(anchorHead,player.position)<500;
            anchorStep=anchorStepEndsFlight?Vec3{}:sourceAnchorMove(anchorDirection,-500);
            anchorStepTarget={anchorHead.x+anchorStep.x,anchorHead.y+anchorStep.y,anchorHead.z+anchorStep.z};}
        anchorHead.x+=anchorStep.x/3;anchorHead.y+=anchorStep.y/3;anchorHead.z+=anchorStep.z/3;
        if(anchorPhaseTicks%3==0){anchorHead=anchorStepTarget;if(anchorStepEndsFlight)state(AnchorPhase::Recovering);}return;
    }
    if(anchorPhase==AnchorPhase::Recovering){if(anchorTicks>=37)finish();return;}
    if(anchorPhase==AnchorPhase::Pulling){
        if((anchorPhaseTicks-1)%3==0){auto endpoint=sourceAnchorPull(player.position,anchorTarget,(anchorPhaseTicks-1)/3,world,mission);
            player.attempted=endpoint.attempted;
            if(auto stop=sweepAnchorBody(world,player.position,endpoint.position)){endpoint.position=*stop;endpoint.finished=true;}
            auto vertical=sourceAnchorVertical(endpoint.position,static_cast<int>(player.velocityY/10),player.grounded,world,mission.footOffset);
            if(auto stop=sweepAnchorBody(world,endpoint.position,vertical.position)){
                vertical.position=*stop;vertical.upper=0;vertical.grounded=false;endpoint.finished=true;}
            // The three interpolated updates travel the direct chord rather
            // than the two planning legs. Guard that path as well.
            if(auto stop=sweepAnchorBody(world,player.position,vertical.position)){
                vertical.position=*stop;vertical.upper=0;vertical.grounded=false;endpoint.finished=true;}
            anchorStep={vertical.position.x-player.position.x,vertical.position.y-player.position.y,vertical.position.z-player.position.z};
            anchorStepTarget=vertical.position;
            player.velocityY=vertical.upper*10;player.grounded=vertical.grounded;anchorStepEndsFlight=endpoint.finished;}
        player.position.x+=anchorStep.x/3;player.position.y+=anchorStep.y/3;player.position.z+=anchorStep.z/3;
        if(anchorPhaseTicks%3==0){player.position=anchorStepTarget;if(anchorStepEndsFlight){anchorConnected=false;state(AnchorPhase::Jumping);}}return;
    }
    if(anchorPhase==AnchorPhase::Jumping){
        player.attempted=player.position;
        if((anchorPhaseTicks-1)%3==0){int upper=static_cast<int>(player.velocityY/10);if(anchorPhaseTicks==19)upper+=400;
            auto vertical=sourceAnchorVertical(player.position,upper,player.grounded,world,mission.footOffset);
            if(vertical.position.y>player.position.y)if(auto stop=sweepAnchorBody(world,player.position,vertical.position)){
                vertical.position=*stop;vertical.upper=0;vertical.grounded=false;}
            anchorStep={0,vertical.position.y-player.position.y,0};anchorStepTarget=vertical.position;player.velocityY=vertical.upper*10;player.grounded=vertical.grounded;}
        player.position.y+=anchorStep.y/3;if(anchorPhaseTicks%3==0)player.position=anchorStepTarget;if(anchorPhaseTicks>=30)finish();
    }
}
}
