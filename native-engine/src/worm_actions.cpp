#include "campaign.hpp"
#include "worm_ai.hpp"
#include "source_collision.hpp"
#include "anchor_math.hpp"
#include "player_shot.hpp"
#include "source_game_angles.hpp"
#include <cmath>
namespace lp {
namespace {
constexpr double pi=3.141592653589793;
float bearing(Vec3 from,Vec3 to){return sourceGameBearing(from,to);}
float wrap(float value){return sourceGameWrap(value);}
Vec3 offset(Vec3 root,double yaw,int x,int y,int z){auto f=sourceAnchorDirection(yaw,0);int sine=static_cast<int>(f.x*4096),cosine=static_cast<int>(-f.z*4096);
    auto tx=(static_cast<std::int64_t>(cosine)*x+static_cast<std::int64_t>(sine)*z+2048)>>12;
    auto tz=(-static_cast<std::int64_t>(sine)*x+static_cast<std::int64_t>(cosine)*z+2048)>>12;
    return {static_cast<float>(static_cast<float>(root.x)+tx),static_cast<float>(static_cast<float>(root.y)+y),static_cast<float>(static_cast<float>(root.z)-tz)};}
}
void Campaign::orderWorm(EnemyState& enemy){
    auto& worm=enemy.worm;if(worm.motion.substep||worm.active||worm.deferOrder)return;
    int index=static_cast<int>(&enemy-enemies.data());
    enemy.action=wormDecision(originalPlanarDistance(player.position,enemy.position),originalPlanarDistance(worm.home,enemy.position),originalDecisionDistance(player.position,enemy.position),worm.walkTicks/3,worm.heightReady,(ticks-1)/3,index);
    enemy.stateTime=tickSeconds;worm.serialFrame=0;worm.active=true;
}
void Campaign::updateWorm(EnemyState& enemy,const CollisionWorld& world){
    auto& worm=enemy.worm;auto& motion=worm.motion;auto& visual=worm.visual;
    // DriveEnemy admits a reserved slot after the original order pass. Its
    // previous action (including an empty/finished one) owns that source call.
    int duration=enemy.action==501?33:enemy.action==502?10:enemy.action==505?21:30;
    if(enemy.action==0||(motion.substep==0&&worm.serialFrame>=duration)){
        if(enemy.action==502)worm.attacking=false;
        if((ticks-1)%3==2)worm.deferOrder=false;return;
    }
    if(enemy.dead&&worm.serialFrame==0&&motion.substep==0&&(ticks-1)%3!=0)return;
    const bool followTerrain=!enemy.dead&&enemy.action!=505;
    if(motion.substep==0){
        if(followTerrain){auto above=keepTrilidAboveGround(world,enemy.position,worm.home.y);
            if(above.y!=enemy.position.y)enemy.previous=enemy.position=above;}
        int action=enemy.action,frame=worm.serialFrame;
        motion.from=motion.target=enemy.position;visual.fromYaw=visual.targetYaw=enemy.yaw;
        visual.previousPose=visual.motion.pose;visual.previousPoseFrame=visual.motion.poseFrame;
        worm.ignoreBullets=action==502||action==505;
        bool moving=action==500||action==501||action==503||action==504;
        if(action==500){
            // InitRandom has no callers in the original; its separate additive
            // randomValue stays zero. Preserve the home-height/zero-height branch.
            if(!worm.fixedTarget){worm.target=worm.home;if(originalDecisionDistance(worm.home,enemy.position)/2<=enemy.definition.range)worm.target.y=0;worm.fixedTarget=true;}
            float heading=static_cast<float>(enemy.yaw*180/pi)+4;
            double moveYaw=0;if(visual.previousPoseFrame<8){heading=wrap(bearing(enemy.position,worm.target));moveYaw=heading*pi/180;}
            visual.targetYaw=heading*pi/180;
            // At pose frame >=8 the original matrix stays identity, even though
            // the rendered body rotates four degrees. No homing in that phase.
            enemy.position=advanceWormMotion(motion,enemy.position,moveYaw,world);
            worm.attacking=false;worm.active=false;
        }else if(action==501){
            if(!worm.attacking){visual.targetYaw=bearing(enemy.position,player.position)*pi/180;worm.attacking=true;}
            enemy.position=advanceWormMotion(motion,enemy.position,visual.targetYaw,world);
            worm.heightReady=motion.target.y==0;worm.walkTicks=0;
            if(sourceAnchorDistance(player.position,motion.target)<150||frame>=32)worm.active=false;
        }else if(action==503||action==504){
            worm.target=action==503?player.position:worm.home;worm.attacking=false;
            if(!worm.fixedTarget){float heading=wrap(bearing(enemy.position,worm.target));
                if(action==504&&std::abs(heading-static_cast<float>(enemy.yaw*180/pi))<90)heading/=1.5f;
                visual.targetYaw=wrap(heading)*pi/180;worm.fixedTarget=true;}
            double pitch=action==503?enemy.bodyAngles.x*pi/180:0;
            float rawHeight=static_cast<float>(enemy.position.y+sourceWormDisplacement(visual.targetYaw,pitch).y);
            enemy.position=advanceWormMotion(motion,enemy.position,visual.targetYaw,world,pitch);
            // DWormMove tests its pre-collision temporary endpoint when clearing
            // body pitch. The adjusted temporary position is not the move vector.
            double targetHeight=action==503?player.position.y:worm.target.y;
            if(std::abs(targetHeight-motion.from.y)<=(action==503?500:200)&&rawHeight<targetHeight)enemy.bodyAngles.x=0;
            if(action==503){worm.active=false;}
            else if(originalPlanarDistance(worm.target,motion.target)>2000)worm.fixedTarget=worm.active=false;
        }else if(action==505){
            if(frame<15){auto normal=worm.generatorNormal;Vec3 delta{};
                if(static_cast<int>(normal.x)||static_cast<int>(normal.y)||static_cast<int>(normal.z)){
                    auto unit=sourceNormalized({normal.x/64,normal.y/64,normal.z/64});double distance=(15-frame)*20;
                    delta={unit.x*distance,unit.y*distance,unit.z*distance};}
                motion.target={static_cast<float>(worm.generatorPosition.x-delta.x),static_cast<float>(worm.generatorPosition.y-delta.y-(450-frame*30)),static_cast<float>(worm.generatorPosition.z-delta.z)};
                if(frame==0)motion.from=motion.target;
            }
            visual.targetYaw=0;enemy.bodyAngles={};if(frame>=20)worm.active=false;
        }else if(action==502){
            worm.attacking=false;
            if(frame==0){auto camera=playerCamera(player.position,player.yaw+cameraYawOffset,aimPitch,firstPerson,mountedVehicle>=0,world);
                worm.deathSplash=offset(enemy.position,static_cast<int>(bearing(enemy.position,camera.eye))*pi/180,0,200,200);
                effects.spawn(EffectKind::AkridSplash,worm.deathSplash);cues.push_back(Cue::SpiderDeath);}
            if(frame>=5)worm.frozen=true;
            if(frame>=9){auto camera=playerCamera(player.position,player.yaw+cameraYawOffset,aimPitch,firstPerson,mountedVehicle>=0,world);
                effects.spawn(EffectKind::AkridDissolve,enemy.position);
                // Original second splash unexpectedly overwrites the removed
                // actor with a rotated local vector, not a world-relative one.
                motion.target=offset({},static_cast<int>(bearing(enemy.position,camera.eye))*pi/180,-100,100,200);
                effects.spawn(EffectKind::AkridDissolve,motion.target);enemy.position=motion.target;
                enemy.dead=enemy.removed=true;enemy.definition.enabled=0;worm.active=false;worm.deadSignal=true;
            }
            enemy.position=advanceWormDeath(motion,enemy.position,world);
        }else if(action==506){worm.attacking=false;}
        else throw std::runtime_error("Unsupported live worm action");
        if(action==500||action==503||action==504){worm.heightReady=motion.target.y>=worm.home.y-500&&motion.target.y<=worm.home.y+500;}
        if(action==500||action==503||action==504||action==506){
            if(frame%30==29){worm.fixedTarget=false;if(action==504||action==506)worm.active=false;}
            visual.motion.pose=0;visual.motion.poseFrame=(worm.walkTicks/3)%17;worm.walkTicks+=3;
        }else {visual.motion.pose=action==502?2:1;visual.motion.poseFrame=action==501?frame%11:frame;}
        // Stroll/pursuit re-request their action every source update, resetting
        // serialFrame to zero but not their walking clip. Retain the preceding
        // sample across those requests so 60-FPS presentation really blends it.
        ++worm.serialFrame;
        // Movement helpers own their first interpolation substep. The common
        // path below owns all other actions and the remaining two substeps.
        if(moving||action==502)motion.substep=0;
    }
    if(followTerrain&&motion.substep==0)motion.target=keepTrilidAboveGround(world,motion.target,worm.home.y);
    double fraction=enemy.removed?1.:(motion.substep+1)/3.;enemy.position=interpolate(motion.from,motion.target,fraction);
    if(followTerrain)enemy.position=keepTrilidAboveGround(world,enemy.position,worm.home.y);
    enemy.yaw=fraction>=1?visual.targetYaw:interpolateAngle(visual.fromYaw,visual.targetYaw,fraction);motion.substep=(motion.substep+1)%3;
    if(motion.substep==0)worm.deferOrder=false;
}
void Campaign::wormContact(EnemyState& enemy,bool sourceCallback){
    if(enemy.dead||enemy.worm.ignoreBullets)return;int rammer=-1;
    for(int id=0;id<actorCount();id++){ActorScope scope(*this,id);
        if(health<=0||hurtTicks||sourceAnchorDistance(player.position,enemy.position)>=300)continue;
        if(mountedVehicle<0)damagePlayerContact(enemy.definition.power[0],enemy.position);
        else if(rammer<0)rammer=id;
    }
    if(sourceCallback&&rammer>=0){ActorScope scope(*this,rammer);damageEnemy(static_cast<size_t>(&enemy-enemies.data()),200,true);}
}
}
