#include "campaign.hpp"
#include "suit_ai.hpp"
#include "soldier_ai.hpp"
#include "source_collision.hpp"
#include "anchor_math.hpp"
#include <cmath>
namespace lp {
namespace {
bool oldSuitWalking(int action){return action==1100||action==1102||(action>=1104&&action<=1108);}
bool newSuitWalking(int action){return action==900||action==902;}
void advanceSuit(EnemyState& enemy,bool walking){
    auto& motion=enemy.suit.motion;double fraction=(motion.substep+1)/3.;
    enemy.position=interpolate(motion.from,motion.target,fraction);motion.substep=(motion.substep+1)%3;
    if(walking)enemy.soldierWalkFrames+=1./3.;
}
void planSuit(EnemyState& enemy,const CollisionWorld& world,const Mission& mission,double forward,double lateral,bool twice=false){
    auto& motion=enemy.suit.motion;motion.from=motion.target=enemy.position;motion.ending=false;
    if(forward||lateral){
        auto delta=sourceYawOffset({lateral,0,forward},enemy.yaw);
        auto step=sourceEnemyStep(motion.target,motion.from,delta,motion.upper,world,mission);
        motion.target=step.position;motion.upper=step.upper;motion.ending=step.wallHit;
        // DVitalApproach invokes collision twice without updating prevPos.
        // Both calls advance gravity, even if the first call ended the action.
        if(twice){step=sourceEnemyStep(motion.target,motion.from,delta,motion.upper,world,mission);motion.target=step.position;motion.upper=step.upper;motion.ending|=step.wallHit;}
    }
}
}
void Campaign::orderNewSuit(EnemyState& enemy){
    auto& motion=enemy.suit.motion;if(motion.substep)return;
    bool entering=motion.ending||enemy.action<900||enemy.action>909||(enemy.action!=900&&enemy.stateTime>newSuitDuration(enemy.action)+1e-8);
    if(entering){
        int range=static_cast<int>(originalPlanarDistance(player.position,enemy.position));
        // GmAreaNo is zero-based: the special jump belongs to Chapter 8.
        enemy.action=newSuitDecision(range,missionKey.starts_with("8-")?7:0,random(100));
        enemy.stateTime=tickSeconds;enemy.suit.landingFrames=0;enemy.suit.jumpFrame=-1;
    }
}
bool Campaign::updateNewSuit(EnemyState& enemy,const CollisionWorld& world){
    auto& motion=enemy.suit.motion;
    if(motion.substep){advanceSuit(enemy,newSuitWalking(enemy.action));return enemy.action==902||enemy.action==903;}
    auto previous=player.previous;
    int action=enemy.action;
    if(action==908){
        // The recovered NotMove method keeps animCode, advances only its
        // sample, and does not run movement or the empty elevation helper.
        int frame=static_cast<int>(std::max(0.,std::floor((enemy.stateTime-tickSeconds)*10+1e-8)));
        enemy.suit.previousPose=motion.pose;enemy.suit.previousPoseFrame=motion.poseFrame;
        motion.from=motion.target=enemy.position;motion.poseFrame=frame%20;
        if(frame==0)enemy.suit.previousPoseFrame=motion.poseFrame;
        motion.ending=frame>=19;enemy.soldierWalkFrames=0;
        advanceSuit(enemy,false);return false;
    }
    if(action==909){
        auto& jump=enemy.suit;int frame=static_cast<int>(std::max(0.,std::floor((enemy.stateTime-tickSeconds)*10+1e-8)));
        jump.previousPose=motion.pose;jump.previousPoseFrame=motion.poseFrame;
        jump.jumpFrame=frame;motion.from=motion.target=enemy.position;motion.ending=false;
        if(frame==0)enemy.yaw=sourceGameBearing(enemy.position,previous)*3.141592653589793/180;
        double speed=frame<5?0:frame<14?frame*20.:200.;double up=frame>=5&&frame<14?frame*20.:0;
        // Recovered type-5 snow plumes, before movement on landing, after it
        // for the frame-4 take-off burst. Use an actor-owned fresh transform.
        auto plume=[&](Vec3 root,Vec3 local){auto offset=sourceYawOffset(local,enemy.yaw);
            effects.spawn(EffectKind::SnowBurst,{static_cast<float>(static_cast<float>(root.x)+offset.x),static_cast<float>(static_cast<float>(root.y)+offset.y),static_cast<float>(static_cast<float>(root.z)+offset.z)});};
        static constexpr std::array<Vec3,12> plumes{{{70,-200,300},{-70,0,400},{70,200,500},{-70,400,600},
            {-270,200,400},{270,0,300},{-270,-200,200},{270,-200,400},{70,-300,400},{70,-400,400},{70,-500,400},{70,-600,300}}};
        static constexpr int starts[]{0,0,4,7,8,9,10,11,12};
        int landing=jump.landingFrames;
        if(landing>0){speed=std::max(0,200-landing*25);if(landing<=7)for(int i=starts[landing];i<starts[landing+1];i++)plume(motion.from,plumes[i]);}
        auto step=sourceEnemyJumpStep(motion.from,motion.from,sourceYawOffset({0,up,speed},enemy.yaw),motion.upper,world,mission,missionKey.starts_with("8-"));
        motion.target=step.position;motion.upper=step.upper;motion.ending=step.wallHit;
        if(frame<=4){motion.pose=22;motion.poseFrame=frame;if(frame==4)plume(motion.target,{0,-300,-100});}
        else if(frame>=10&&frame<=13){motion.pose=23;motion.poseFrame=0;}
        if(frame>=15&&step.grounded){if(landing>=1&&landing<=7){motion.pose=24;motion.poseFrame=landing-1;}++jump.landingFrames;}
        if(jump.landingFrames>15){jump.landingFrames=0;motion.ending=true;}
        if(frame==0){jump.previousPose=motion.pose;jump.previousPoseFrame=motion.poseFrame;}
        enemy.soldierWalkFrames=0;enemy.drawYaw=enemy.yaw;advanceSuit(enemy,false);return false;
    }
    double forward=0,lateral=0;
    constexpr double radians=3.141592653589793/180;
    int frame=static_cast<int>(std::max(0.,std::floor((enemy.stateTime-tickSeconds)*10+1e-8)));
    if(action==900||action==902){enemy.yaw=sourceGameBearing(enemy.position,previous)*radians;forward=30;}
    else if(action==904)forward=60;
    else if(action==905)forward=-80;
    else if(action==906)lateral=-50;
    else if(action==907)lateral=50;
    else if(action==903)enemy.yaw=sourceGameBearing(enemy.position,previous)*radians;
    if(frame==0&&(action>=904&&action<=907))enemy.yaw=sourceGameBearing(enemy.position,previous)*radians;
    planSuit(enemy,world,mission,forward,lateral);
    if(action==900||action==902||(action==904&&frame==0))enemy.yaw=sourceGameBearing(motion.target,previous)*radians;
    if(action==904||action==905){int base=action==904?5:8;motion.pose=frame<4?base:frame<5?base+1:base+2;motion.poseFrame=frame<4?frame:frame<5?frame-4:frame-5;}
    else if(action==906||action==907){int base=action==906?11:14;motion.pose=frame<7?base:frame<8?base+1:base+2;motion.poseFrame=frame<7?frame:frame<8?frame-7:frame-8;}
    else{motion.pose=newSuitWalking(action)?1:0;motion.poseFrame=static_cast<int>(std::floor(enemy.soldierWalkFrames+1e-8))%(newSuitWalking(action)?16:2);}
    motion.ending|=action==900?(ticks-1)/3>=4:action==902||action==903||(action==904||action==905?frame>=9:action==906||action==907?frame>=15:false);
    if(!newSuitWalking(action))enemy.soldierWalkFrames=0;
    advanceSuit(enemy,newSuitWalking(action));
    enemy.drawYaw=enemy.yaw;return action==902||action==903;
}
void Campaign::orderOldSuit(EnemyState& enemy){
    constexpr double pi=3.141592653589793;
    auto& motion=enemy.suit.motion;if(motion.substep)return;
    double range=originalPlanarDistance(player.position,enemy.position);
    bool entering=motion.ending||enemy.action<1100||enemy.action>1108||enemy.stateTime>oldSuitDuration(enemy.action)+1e-8;
    if(entering){
        // The original old-suit branch uses the same cleared-output angle
        // quirk as Nevec: no invented elevation-based loss while alerted.
        auto sourceAngle=[&](double yaw){float angle=std::fmod(static_cast<float>(yaw*180/pi),360.f);if(angle>=180)angle-=360;if(angle< -180)angle+=360;return angle;};
        enemy.soldierAlert=nevecWorldPerception(enemy.soldierAlert,enemy.soldierHit,player.position,enemy.position,sourceAngle(enemy.yaw));
        enemy.soldierHit=false;
        // Source scans all 28 slots, including zero-position unassigned slots.
        // Preserve their decision/RNG semantics without creating phantom actors
        // or limiting the native world's capacity to the phone's pool size.
        int crowd=-1;bool neighbours=false;size_t own=static_cast<size_t>(&enemy-enemies.data());
        if(enemy.soldierAlert)for(size_t index=0;index<std::max<size_t>(28,enemies.size());index++)if(index!=own){
            Vec3 position=index<enemies.size()?enemies[index].position:Vec3{};
            if(originalPlanarDistance(position,enemy.position)<500){neighbours=true;int choice=random(6);
                // ReqAct ignores an unforced repeat of MoveOnly. Later choices
                // may still request an action, but every neighbour draws RNG.
                if(crowd<0&&(choice!=0||enemy.action!=1100))crowd=choice;}}
        if(!neighbours||crowd>=0){enemy.action=oldSuitDecision(static_cast<int>(range),enemy.soldierAlert,crowd<0?random(100):0,crowd);enemy.stateTime=tickSeconds;}
    }
}
bool Campaign::updateOldSuit(EnemyState& enemy,const CollisionWorld& world){
    constexpr double pi=3.141592653589793;
    auto& motion=enemy.suit.motion;
    if(motion.substep){advanceSuit(enemy,oldSuitWalking(enemy.action));return enemy.action==1102||enemy.action==1103;}
    int action=enemy.action;
    if(action==1108){
        // DVitalAllound is a one-source-frame action; its sweep counter and
        // walking animation counter persist across calls. The zero-speed
        // movement helper and elevation helper intentionally do nothing.
        if(enemy.soldierAlert){enemy.yaw=sourceGameBearing(enemy.position,player.previous)*pi/180;enemy.soldierLook=0;}
        else {int look=enemy.soldierLook;float sweep=static_cast<float>(look<20?look:look<60?-(look-20):look-60);
            float angle=static_cast<float>(enemy.yaw*180/pi)+sweep/10.f;angle=std::fmod(angle,360.f);if(angle>=180)angle-=360;if(angle< -180)angle+=360;enemy.yaw=angle*pi/180;}
        if(enemy.soldierHit||enemy.soldierAlert)enemy.soldierLook=0;
        ++enemy.soldierLook;planSuit(enemy,world,mission,0,0);
        motion.pose=1;motion.poseFrame=static_cast<int>(std::floor(enemy.soldierWalkFrames+1e-8))%14;motion.ending=true;
        advanceSuit(enemy,true);enemy.drawYaw=enemy.yaw;return false;
    }
    double forward=0,lateral=0;
    int frame=static_cast<int>(std::max(0.,std::floor((enemy.stateTime-tickSeconds)*10+1e-8)));
    if(action==1100||action==1102){enemy.yaw=sourceGameBearing(enemy.position,player.position)*pi/180;forward=50;}
    else if(action==1104)forward=40; // Two calls, not one combined 80-unit segment.
    else if(action==1105)forward=-40;
    else if(action==1106)lateral=-40;
    else if(action==1107)lateral=40;
    else if(action==1103)enemy.yaw=sourceGameBearing(enemy.position,player.position)*pi/180;
    if(frame==0&&(action>=1104&&action<=1107))enemy.yaw=sourceGameBearing(enemy.position,player.position)*pi/180;
    planSuit(enemy,world,mission,forward,lateral,action==1104);
    if(action==1100||action==1102)enemy.yaw=sourceGameBearing(motion.target,player.previous)*pi/180;
    if(action==1104&&frame==0)enemy.yaw=sourceGameBearing(motion.target,player.position)*pi/180;
    // Goaway still uses the source's forward-walk pose: body/watch facing
    // coincide even though its displacement is backwards.
    motion.pose=action==1106?3:action==1107?4:oldSuitWalking(action)?1:0;
    motion.poseFrame=static_cast<int>(std::floor(enemy.soldierWalkFrames+1e-8))%14;
    motion.ending|=action==1100||action==1102||action==1103||action==1108||(action==1104||action==1105?frame>=9:frame>=13);
    if(!oldSuitWalking(action)){motion.poseFrame=0;enemy.soldierWalkFrames=0;}
    advanceSuit(enemy,oldSuitWalking(action));
    enemy.drawYaw=enemy.yaw;
    return action==1102||action==1103;
}
}
