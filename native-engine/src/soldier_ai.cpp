#include "campaign.hpp"
#include "soldier_ai.hpp"
#include "source_collision.hpp"
#include "anchor_math.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
void Campaign::orderNevec(EnemyState& enemy){
    constexpr double pi=3.141592653589793;
    auto& motion=enemy.nevec;if(motion.substep)return;
    bool entering=motion.ending||enemy.action<710||enemy.action>728||enemy.stateTime>nevecDuration(enemy.action)+1e-8;
    if(entering){
        // yaw already is the runtime angle; the MDT loader owns its initial
        // authored-angle conversion. Do not apply that conversion a second time.
        auto sourceAngle=[&](double yaw){float angle=std::fmod(static_cast<float>(yaw*180/pi),360.f);if(angle>=180)angle-=360;if(angle< -180)angle+=360;return angle;};
        enemy.soldierAlert=nevecWorldPerception(enemy.soldierAlert,enemy.soldierHit,player.position,enemy.position,sourceAngle(enemy.yaw));
        enemy.soldierHit=false;
        int neighbours=0;for(const auto& other:enemies)if(&other!=&enemy&&other.definition.type==15&&other.definition.enabled&&
            originalPlanarDistance(other.position,enemy.position)<2000)++neighbours;
        bool grenade=std::any_of(projectiles.begin(),projectiles.end(),[](const auto& p){return p.grenade;});
        enemy.action=nevecDecision(neighbours>2?1:neighbours>1?0:2,enemy.soldierAlert,enemy.definition.movement,originalDecisionDistance(player.position,enemy.position),grenade,random(100));
        enemy.stateTime=tickSeconds;
    }
}
bool Campaign::updateNevec(EnemyState& enemy,const CollisionWorld& world){
    constexpr double pi=3.141592653589793;
    auto& motion=enemy.nevec;
    bool sourceUpdate=motion.substep==0;
    if(sourceUpdate){
    float distance=nevecWorldDistance(player.position,enemy.position);
    motion.ending=false;motion.from=motion.target=enemy.position;
    int action=enemy.action;
    bool moving=action==712||action==713||action==714||action==719||action==720||action==721||action==722||action==723||action==724||action>=725;
    if(action==716){
        // The source watch action lasts one frame but its 80-frame sweep persists.
        if(enemy.soldierAlert)enemy.soldierLook=0;
        else {int look=enemy.soldierLook;float sweep=static_cast<float>(look<20?look:look<60?-(look-20):look-60);
            enemy.yaw=sourceGameWrap(static_cast<float>(enemy.yaw*180/pi)+sweep/10.f)*pi/180;}
        enemy.soldierLook=(enemy.soldierLook+1)%80;
    }
    if(action==717&&enemy.soldierAlert)enemy.yaw=sourceGameBearing(enemy.position,player.previous)*pi/180;
    // Stationary firing deliberately never calls DNevecSetAnimCommon. It
    // changes collision/shot facing while retaining the last visible pose.
    if(action!=717)enemy.drawYaw=enemy.yaw;
    if(moving){
        bool buck=action==719||action==720||action==721||action==724,strafe=action>=725;
        int frame=static_cast<int>(std::floor((enemy.stateTime-tickSeconds)*10+1e-7));
        auto facingTarget=player.position;
        if(action==720||action==721){auto grenade=std::find_if(projectiles.begin(),projectiles.end(),[](const auto& p){return p.grenade&&p.remaining>0;});if(grenade!=projectiles.end())facingTarget=grenade->position;}
        float desired=sourceGameBearing(enemy.position,facingTarget),facing=sourceGameWrap(static_cast<float>(enemy.yaw*180/pi));
        if(!enemy.soldierMoving){enemy.soldierMoving=true;float difference=sourceGameWrap(facing-sourceGameWrap(desired));
            facing=sourceGameWrap(facing-(std::abs(difference)<11.2f?difference:difference/10.f));}
        if(frame==0)facing=desired;
        enemy.yaw=facing*pi/180;
        double minimum=action==724?300:500;
        enemy.drawYaw=enemy.yaw;
        if(distance>=minimum){double speed=strafe?20:action==722||action==723?15:25;
            float headingDegrees=sourceGameWrap(facing+(strafe?(action==725||action==727?90.f:-90.f):0.f));double heading=headingDegrees*pi/180;
            if(strafe)enemy.drawYaw=heading; // EntryEnemy uses DrawAng, not collision/firing yaw.
            auto delta=sourceAnchorMove(sourceAnchorDirection(heading,0),static_cast<int>(buck?-speed:speed));
            auto step=sourceEnemyStep(enemy.position,enemy.position,delta,motion.upper,world,mission);
            motion.target=step.position;motion.upper=step.upper;motion.ending=step.wallHit;
        }else {motion.ending=true;enemy.soldierMoving=false;}
        if(frame>=static_cast<int>(std::lround(nevecDuration(action)*10))-1){motion.ending=true;enemy.soldierMoving=false;}
    }else enemy.soldierWalkFrames=0;
    if(action!=717){motion.pose=moving?(action==725||action==727?3:action==726||action==728?2:1):6;motion.poseFrame=moving?static_cast<int>(std::floor(enemy.soldierWalkFrames+1e-8))%15:0;}
    // Stop/look/stationary-shot use DNevecGetElevCommon, not moving gravity.
    if(!moving)if(auto floor=sourceGround(world,enemy.position,static_cast<int>(enemy.position.y)+150))motion.target.y=*floor;
    bool shooting=enemy.soldierAlert&&(action==717||action==724||action==727||action==728);
    // The original samples historical aim every source-frame call, even when
    // the five-frame fire gate or weapon cooldown prevents the actual shot.
    if(shooting)enemy.soldierAimHistory=random(9);
    }
    double fraction=(motion.substep+1)/3.;
    enemy.position={motion.from.x+(motion.target.x-motion.from.x)*fraction,motion.from.y+(motion.target.y-motion.from.y)*fraction,motion.from.z+(motion.target.z-motion.from.z)*fraction};
    bool moving=enemy.action==712||enemy.action==713||enemy.action==714||enemy.action==719||enemy.action==720||enemy.action==721||enemy.action==722||enemy.action==723||enemy.action==724||enemy.action>=725;
    if(moving)enemy.soldierWalkFrames+=1./3.;
    motion.substep=(motion.substep+1)%3;
    bool shooting=enemy.soldierAlert&&(enemy.action==717||enemy.action==724||enemy.action==727||enemy.action==728);
    return shooting;
}
}
