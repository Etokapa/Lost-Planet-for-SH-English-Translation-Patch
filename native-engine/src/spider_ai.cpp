#include "campaign.hpp"
#include "source_collision.hpp"
#include "anchor_math.hpp"
#include "mantis_ai.hpp"
#include "player_shot.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
namespace {
constexpr double pi=3.141592653589793;
double bearing(Vec3 from,Vec3 to){float x=static_cast<float>(to.x)-static_cast<float>(from.x),z=static_cast<float>(to.z)-static_cast<float>(from.z);
    return x==0&&z==0?0:static_cast<float>(std::atan2(x,-z)*180/pi)*pi/180;}
bool spiderAction(int action){return action==100||action==101||action==104||action==105||action==106||action==107;}
}
void Campaign::orderSpider(EnemyState& enemy){
    auto& spider=enemy.spider;
    if(spider.visual.motion.substep||(!spider.visual.motion.ending&&spiderAction(enemy.action)))return;
    bool home=originalDecisionDistance(enemy.position,enemy.definition.position)<enemy.definition.range;
    auto request=spiderOrder(home,originalDecisionDistance(enemy.position,player.position),spider.alert,spider.alertFrames,spider.surface);
    spider.alert=request.alert;spider.alertFrames=request.frames;
    enemy.action=request.action;enemy.stateTime=tickSeconds;enemy.attackHit=false;spider.serialFrame=0;
}
void Campaign::updateSpider(EnemyState& enemy,const CollisionWorld& world){
    auto& spider=enemy.spider;auto& visual=spider.visual;auto& motion=visual.motion;
    if(enemy.action==102&&spider.serialFrame==0&&motion.substep==0&&(ticks-1)%3!=0)return;
    if(motion.substep==0){
        int action=enemy.action,frame=spider.serialFrame;
        visual.previousPose=motion.pose;visual.previousPoseFrame=motion.poseFrame;
        spider.fromAngles=spider.angles;
        visual.fromYaw=visual.targetYaw=enemy.yaw;motion.from=motion.target=enemy.position;motion.ending=false;
        auto step=[&](Vec3 delta){spider.lastMove=delta;auto result=sourceEnemyStep(motion.target,motion.from,delta,motion.upper,world,mission);
            motion.target=result.position;motion.upper=result.upper;motion.ending|=result.wallHit;};
        auto settle=[&](Vec3 query,bool withAngles=false){
            if(spider.surface!=10)return;
            // A failed original GetElev leaves the supplied Y unchanged.
            double floor;
            if(withAngles){auto ground=sourceGroundSurface(world,query,32767);floor=ground.height.value_or(static_cast<float>(query.y));
                if(ground.angles){spider.angles=*ground.angles;visual.targetYaw=ground.angles->y*pi/180;}}
            else floor=sourceGround(world,query,32767).value_or(static_cast<float>(query.y));
            motion.target.y=std::max(static_cast<double>(static_cast<float>(motion.target.y)-40.f),floor);
        };
        bool dispatched=true;
        if(action==102){
            // DSpiderDown. Serial zero owns the sound/splash, not the hit
            // callback; damage can arrive between source boundaries.
            spider.ignoreBullets=true;
            if(frame==0){
                spider.surface=10;
                auto camera=playerCamera(player.position,player.yaw+cameraYawOffset,aimPitch,firstPerson,mountedVehicle>=0,world);
                int heading=static_cast<int>(static_cast<float>(bearing(enemy.position,camera.eye)*180/pi));
                auto offset=sourceAnchorMove(sourceAnchorDirection(heading*pi/180,0),200);
                spider.deathSplash={static_cast<float>(static_cast<float>(enemy.position.x)+offset.x),static_cast<float>(static_cast<float>(enemy.position.y)+200),static_cast<float>(static_cast<float>(enemy.position.z)+offset.z)};
                effects.spawn(EffectKind::AkridSplash,spider.deathSplash);cues.push_back(Cue::SpiderDeath);
            }
            if(frame>=28){enemy.removed=true;enemy.definition.enabled=0;motion.ending=true;effects.spawn(EffectKind::AkridDissolve,spider.deathSplash);}
            if(frame>=29)motion.ending=true;
            if(spider.surface==10)if(auto floor=sourceGround(world,motion.target,32767);floor&&motion.target.y<*floor)motion.target.y=*floor;
            motion.pose=frame<=14?6:7;motion.poseFrame=frame<=14?frame:std::min(6,frame-15);
        }else if(action==105){
            // Original DriveEnemy has no case-105 body. Preserve that no-op,
            // including a preceding emergence's ignore-bullet latch.
            dispatched=false;
        }else if(action==104){
            spider.ignoreBullets=true;
            if(frame<15){
                auto normal=spider.generatorNormal;Vec3 offset{};
                if(static_cast<int>(normal.x)||static_cast<int>(normal.y)||static_cast<int>(normal.z)){
                    auto unit=sourceNormalized({normal.x/64,normal.y/64,normal.z/64});double length=(15-frame)*20;
                    offset={unit.x*length,unit.y*length,unit.z*length};
                }
                if(spider.generatorPosition.x!=0||spider.generatorPosition.z!=0)
                    motion.target={spider.generatorPosition.x-offset.x,spider.generatorPosition.y-offset.y,spider.generatorPosition.z-offset.z};
                motion.target.y=static_cast<float>(motion.target.y)-(450-frame*30);
                if(frame==0)motion.from=motion.target;
            }
            // Recovered getAngFromNormal clears its aliased output first.
            visual.targetYaw=0;motion.pose=0;motion.poseFrame=frame;motion.ending=frame>=20;
        }else if(action==101){
            spider.ignoreBullets=false;
            if(frame==0){spider.attackHeading=static_cast<int>(static_cast<float>(bearing(enemy.position,player.position)*180/pi));
                while(spider.attackHeading>=180)spider.attackHeading-=360;while(spider.attackHeading< -180)spider.attackHeading+=360;spider.surface=10;}
            if(frame<=4)visual.targetYaw=spider.attackHeading*pi/180;
            if(frame>=12&&frame<=17)step(sourceAnchorMove(sourceAnchorDirection(visual.targetYaw,0),200));
            settle(motion.target);
            motion.pose=frame<=11?2:frame<=18?3:4;motion.poseFrame=frame<=11?frame:frame<=18?frame-12:frame-19;
            motion.ending|=frame>=34;
        }else if(action==100||action==106){
            spider.ignoreBullets=false;bool chase=action==106;
            if(!chase&&!spider.stopped){spider.stopped=true;spider.stopFrames=7;spider.stopCount=0;}
            if(!chase&&!spider.fixedTarget&&enemy.definition.range<=0){dispatched=false;}
            else{
                if(chase)spider.target={player.position.x,0,player.position.z};
                else if(!spider.fixedTarget){spider.target={enemy.definition.position.x,0,enemy.definition.position.z};spider.fixedTarget=true;}
                if(!spider.stopped){
                    if(chase){if(originalPlanarDistance(enemy.position,player.position)>=300)visual.targetYaw=bearing(enemy.position,spider.target);}
                    else visual.targetYaw=mantisTurn(enemy.yaw,bearing(enemy.position,spider.target));
                    int speed=enemy.definition.speed;if(chase&&speed==0)enemy.definition.speed=speed=10;
                    int choice=random(100);auto direction=sourceAnchorDirection(visual.targetYaw+(choice>=50?pi/2:0),0);
                    step(sourceAnchorMove(direction,(choice<35||choice>=50&&choice<70)?speed:-speed));
                }
                // Stroll converts spPos at the query; pursuit converts it
                // when saving spPos. Both therefore query the same ELV Z.
                settle(motion.from,true);
                double range=originalPlanarDistance(spider.target,motion.target);
                if(chase){if(range>enemy.definition.range||frame%30==29){spider.fixedTarget=false;motion.ending=true;}}
                else{if(range<200||frame%30==29)spider.fixedTarget=false;motion.ending=true;}
                spiderWalkStep(spider,chase,range,enemy.definition.range,frame%30);
            }
        }else if(action==107){
            // This unreachable normal-order action uses a shared source scratch
            // displacement. Native worlds keep the last displacement per actor.
            spider.ignoreBullets=false;if(!spider.stopped)step(spider.lastMove);
            if(spider.stopped){if(++spider.stopCount>spider.stopFrames){spider.stopped=false;spider.walkCount=0;}}else ++spider.walkCount;
            dispatched=false;
        }else throw std::runtime_error("Unsupported live spider action");
        if(dispatched)++spider.serialFrame;
        if(frame==0){visual.previousPose=motion.pose;visual.previousPoseFrame=motion.poseFrame;}
    }
    double fraction=enemy.removed?1.:(motion.substep+1)/3.;enemy.position=interpolate(motion.from,motion.target,fraction);
    enemy.yaw=interpolateAngle(visual.fromYaw,visual.targetYaw,fraction);motion.substep=(motion.substep+1)%3;
}
void Campaign::smallAkridContact(EnemyState& enemy,bool sourceCallback){
    if(enemy.dead||enemy.bulletImmune())return;
    int rammer=-1;
    for(int id=0;id<actorCount();id++){
        ActorScope victim(*this,id);
        if(health<=0||hurtTicks>0||std::abs(static_cast<float>(player.position.y)-static_cast<float>(enemy.position.y))>=100||originalPlanarDistance(enemy.position,player.position)>=275)continue;
        if(mountedVehicle<0){int power=enemy.definition.power[enemy.definition.type==12||enemy.action==101?0:1];damagePlayerContact(power,enemy.position,enemy.definition.type==12,power);}
        else{
            if(rammer<0)rammer=id;
            // CollisionEnemiesAndPlayer invokes RespDamageVital only during
            // attack pose 3; other poses ram the spider without pilot damage.
            if(enemy.definition.type==10&&enemy.spider.visual.motion.pose==3)
                damagePlayerContact(enemy.action==101?enemy.definition.power[0]:200,enemy.position,false,enemy.definition.power[0]);
        }
    }
    if(sourceCallback&&rammer>=0){ActorScope source(*this,rammer);damageEnemy(static_cast<size_t>(&enemy-enemies.data()),200,true);}
}
}
