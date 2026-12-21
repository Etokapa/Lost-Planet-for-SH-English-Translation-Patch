#include "campaign.hpp"
#include "anchor_math.hpp"
#include "source_collision.hpp"
#include "source_game_angles.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
bool advancePostReturn(PostState& post){
    if(!post.returning||post.rising)return false;
    ++post.returnTicks;
    if(!post.returnAscending){
        post.raiseTicks=std::max(0,post.returnStart-post.returnTicks);
        // State 0 visits -1 before switching to State 1: one extra source call.
        if(post.returnTicks>=post.returnStart+3){post.returnAscending=true;post.returnStart=post.returnTicks=0;}
        return false;
    }
    post.owner=post.returnOwner;post.raiseTicks=std::min(72,post.returnStart+post.returnTicks);
    if(post.returnTicks<std::max(3,72-post.returnStart))return false;
    post.returning=post.returnAscending=false;post.active=true;post.raiseTicks=72;++post.captures;return true;
}
void Campaign::captureCpuPost(int index){
    if(!duel.enabled||!duel.training||index<0||index>=static_cast<int>(posts.size()))return;
    const auto& object=mission.objects[index];if(object.type!=1||!object.enabled)return;
    // DcpuRivalPostMove adds 100 at <400 units and signals RivalPostPort.
    // RivalPostPort is consumed AFTER MoveMan3, not during enemy execution.
    awardDuel(1,100,false);duel.pendingCpuPost=index;
}
void Campaign::processCpuPostSignal(){
    int index=duel.pendingCpuPost;duel.pendingCpuPost=-1;if(index<0)return;
    auto& post=posts.at(index);if(post.owner==1)return;
    penalizeDuelDisplay(0);post.owner=1;post.activator=-1;post.active=false;
    if(!post.returning){post.returnAscending=false;post.returnStart=post.raiseTicks;post.returnTicks=0;}
    post.returning=true;post.returnOwner=1;
}
void Campaign::enableDuel(const CollisionWorld& world,Vec3 rivalSpawn,double rivalYaw,int limit,bool training){
    enableCoop(world);duel={};duel.enabled=true;duel.training=training;duel.limitTicks=std::clamp(limit,1,3600)*30;friendlyFire=true;missionKey="arena";
    duel.spawns={player.position,rivalSpawn};duel.yaws={player.yaw,rivalYaw};
    auto& rival=actor(1);if(auto floor=world.ground(rivalSpawn,32767))rivalSpawn.y=*floor;
    rival.player.position=rival.player.previous=rival.player.attempted=rivalSpawn;rival.player.yaw=rival.player.previousYaw=rivalYaw;rival.playerHistory.assign(10,rivalSpawn);
    for(auto& enemy:enemies)if(enemy.definition.type==23){enemy.guardState=2;enemy.guardTicks=0;enemy.action=1200;enemy.cyclops={};}
}
void Campaign::awardDuel(int id,int amount,bool combo){
    if(!duel.enabled||id<0||id>1)return;duel.points[id]=std::clamp(duel.points[id]+amount,0,100000000);
    if(combo&&!(duel.training&&id==1)&&!duel.comboInterrupted[id]){++duel.combos[id];duel.comboPhases[id]=1;}
}
void Campaign::penalizeDuelDisplay(int id,int amount){
    if(duel.enabled&&id>=0&&id<2&&amount>=0)duel.displayedPoints[id]=std::max(0,duel.displayedPoints[id]-amount);
}
void Campaign::breakDuelCombo(int id){
    if(!duel.enabled||id<0||id>1||(duel.training&&id==1))return;
    duel.combos[id]=0;duel.comboPhases[id]=2;duel.comboInterrupted[id]=true;
}
void Campaign::advanceDuelScoreFrame(){
    for(int id=0;id<2;id++){
        switch(duel.comboPhases[id]){
        case 0:
            if(duel.combos[id]>1)++duel.comboFrames[id];
            if(duel.comboFrames[id]>70){duel.combos[id]=0;duel.comboFrames[id]=0;duel.comboPhases[id]=2;}
            break;
        case 1:
            duel.comboFrames[id]=1;
            if(duel.combos[id]>1)duel.comboBonuses[id]=50+(duel.combos[id]-1)*10;
            duel.comboPhases[id]=0;break;
        case 2:
            awardDuel(id,duel.comboBonuses[id],false);duel.lastComboBonuses[id]=duel.comboBonuses[id];
            duel.comboAwardTicks[id]=duel.comboBonuses[id]>0?ticks:-1;
            duel.comboBonuses[id]=duel.comboFrames[id]=duel.comboPhases[id]=0;break;
        }
        // DrawOnMain catches up by 10 per original 100-ms frame. Keep this
        // deterministic and independent of the desktop presentation rate.
        duel.displayedPoints[id]=std::min(duel.points[id],duel.displayedPoints[id]+10);
        duel.comboInterrupted[id]=false;
    }
}
void Campaign::completePost(PostState& post){
    ++post.captures;post.activator=-1;
}
bool Campaign::advanceDuelRespawn(const CollisionWorld& world){
    if(!duel.enabled)return false;int id=activeActor_;auto& remaining=duel.respawnTicks[id];
    if(health<=0&&!remaining){
        // MoveMan3: state 60 visits frames 0..18, then state 84 visits
        // 0 twice (DeadFlag pauses ProcPlayerState), followed by 1..19.
        // Its first normal-state callback is 3.8 seconds after the death.
        remaining=115;++duel.deaths[id];
        // Original points duel rewards enemy kills/posts, not player deaths.
        // Death counts remain native statistics; they must not create combos.
    }
    if(!remaining)return false;
    player.previous=player.position;player.previousYaw=player.yaw;walking=firing=false;
    if(remaining==61){health=maximumHealth;hurtTicks=hitReactionTicks=0;hitReactionAction=24;}
    if(--remaining==0){
        if(mountedVehicle>=0){auto& suit=vehicles.at(mountedVehicle);suit.owner=-1;suit.entered=false;}
        auto saved=actor(id);
        Mission source=mission;source.enemies.clear();source.triggers.clear();source.events.clear();source.vehicles.clear();source.spawn=duel.spawns[id];source.yaw=180-static_cast<int>(duel.yaws[id]*180/3.141592653589793);
        Campaign fresh;fresh.reset(source,world);auto& owned=actor(id);owned=static_cast<PlayerState&>(fresh);
        // State 84 resets spatial/action state and health, NOT the loadout,
        // remaining heat, grenades, world pickups or user control preferences.
        owned.heat=saved.heat;owned.inventory=saved.inventory;owned.activeSlot=saved.activeSlot;
        owned.weaponType=saved.weaponType;owned.rounds=saved.rounds;owned.magazine=saved.magazine;owned.grenades=saved.grenades;
        owned.heatDrops=std::move(saved.heatDrops);owned.pickups=std::move(saved.pickups);owned.testing=saved.testing;
        owned.shots=saved.shots;owned.hits=saved.hits;owned.damageTaken=saved.damageTaken;owned.lastDamage=saved.lastDamage;
        owned.controlTypeB=saved.controlTypeB;owned.firstPerson=saved.firstPerson;owned.manualAim=saved.manualAim;
        owned.anchorAim=saved.anchorAim;
        owned.playerRelativePitch=saved.playerRelativePitch;owned.playerRelativeYaw=saved.playerRelativeYaw;owned.playerPoseDirection=saved.playerPoseDirection;
        duel.combos[id]=duel.comboFrames[id]=duel.comboPhases[id]=duel.comboBonuses[id]=duel.lastComboBonuses[id]=0;
        duel.comboAwardTicks[id]=-1;
        duel.comboInterrupted[id]=false;
    }
    return true;
}
void Campaign::updateDuel(const CollisionWorld& world){
    // Close the recovered 100-ms score frame after its three simulation
    // substeps. Enemy-kill credit precedes player-hit interruption in the
    // original; the interruption latch prevents projectile-list/slot bias.
    // A shortened native match still closes its last partial frame once.
    if(ticks%3==0||ticks>=duel.limitTicks)advanceDuelScoreFrame();
    if(ticks>=duel.limitTicks){for(int id=0;id<2;id++)if(duel.combos[id]>1){awardDuel(id,50+(duel.combos[id]-1)*10,false);duel.combos[id]=0;}
        duel.winner=duel.points[0]==duel.points[1]?-1:duel.points[0]>duel.points[1]?0:1;phase=CampaignPhase::Success;cues.push_back(Cue::Success);}
}
// Explicit automation pilot, never the player-facing CPU Training opponent.
CampaignInput Campaign::duelTestPilot(const CollisionWorld& world){
    ActorScope scope(*this,1);CampaignInput input;if(health<=0||postAction>=0)return input;
    Vec3 destination=actor(0).player.position;double best=1e30;
    // Source CPU chooses opponents, neutral/enemy Data Posts, and ammunition.
    // Preserve that purpose split; combat remains the same real player simulation.
    if((ticks/180)%3==1){for(size_t i=0;i<posts.size();i++){const auto& object=mission.objects[i];if(object.type!=1||!object.enabled||posts[i].owner==1||posts[i].rising)continue;
        double distance=std::hypot(player.position.x-object.position.x,player.position.z-object.position.z);if(distance<best){best=distance;destination=object.position;}}
        if(nearbyPost()>=0){input.held=Attack;return input;}}
    else{for(const auto& enemy:enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type!=13&&enemy.definition.type!=15){
        double distance=std::hypot(player.position.x-enemy.position.x,player.position.z-enemy.position.z);if(distance<best){best=distance;destination=enemy.position;}}}
    double dx=destination.x-player.position.x,dz=destination.z-player.position.z,range=std::hypot(dx,dz),error=std::remainder(std::atan2(dx,-dz)-player.yaw,6.283185307179586);
    input.turn=std::clamp(-error/(1.8*tickSeconds),-1.,1.);if(range>1200&&std::abs(error)<.2)input.forward=1;
    else if(range<450)input.forward=-.5;
    Vec3 muzzle=player.position;muzzle.y+=150;destination.y+=120;
    if(std::abs(error)<.15&&!world.raycast(muzzle,destination))input.held=Attack;
    if(ticks%300==0&&range<1600)input.pressed|=Grenade;
    if(ticks%150==0)input.pressed|=Pickup;
    return input;
}
void Campaign::orderCyclops(EnemyState& enemy){
    constexpr double pi=3.141592653589793;auto& state=enemy.cyclops;if(state.substep)return;
    auto destination=player.position;double distance=originalPlanarDistance(enemy.position,destination),home=originalPlanarDistance(enemy.position,enemy.definition.position);
    auto start=[&](int action){enemy.action=action;state.frame=0;state.active=true;state.ending=false;};
    if(!state.active){
        if(enemy.guardState==4)start(1211);
        else {
            int choice=random(100);
            float dx=static_cast<float>(destination.x)-static_cast<float>(enemy.position.x),dy=static_cast<float>(destination.y)-static_cast<float>(enemy.position.y),dz=static_cast<float>(destination.z)-static_cast<float>(enemy.position.z);
            float distance3=static_cast<float>(std::sqrt(static_cast<double>(dx*dx+dy*dy+dz*dz)));
            int bearing=static_cast<int>(sourceGameBearing(enemy.position,destination)-static_cast<float>(enemy.yaw*180/pi));
            while(bearing>=180)bearing-=360;while(bearing< -180)bearing+=360;
            if(!state.found){if(state.hit||(distance3<2000&&std::abs(bearing)<45))state.found=true;}
            else if(distance3>=3000)state.found=false;
            state.hit=false;int action=cyclopsDecision(state.found,enemy.guardState==2||enemy.guardState==3,state.previousAction,static_cast<int>(distance),static_cast<int>(home),choice);
            if(action!=1208)state.previousAction=action;start(action);
        }
    }
}
void Campaign::updateCyclops(EnemyState& enemy,const CollisionWorld& world){
    constexpr double pi=3.141592653589793;auto& state=enemy.cyclops;
    auto range=[](Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.z-b.z);};
    auto heading=[](Vec3 a,Vec3 b){return sourceGameBearing(a,b)*3.141592653589793/180;};
    enemy.shotCooldown=std::max(0.,enemy.shotCooldown-tickSeconds);
    if(state.substep==0){
        auto destination=player.position;
        state.from=state.target=enemy.position;state.fromYaw=state.targetYaw=enemy.yaw;state.fromRoll=state.targetRoll=enemy.roll;state.ending=false;
        auto ground=[&](){if(auto floor=sourceGround(world,state.target,static_cast<int>(state.target.y)+150);floor&&state.target.y<*floor)state.target.y=*floor;};
        auto move=[&](int x,int z){
            auto delta=sourceYawOffset({static_cast<double>(x),0,static_cast<double>(z)},state.targetYaw);
            auto step=sourceCyclopsStep(state.target,state.from,delta,world,mission);
            state.target=step.position;state.targetRoll=0;state.ending|=step.wallHit;
        };
        switch(enemy.action){
        case 1200:ground();state.ending=true;break; // DCyclopsStop checks the global frame, already >= 9.
        case 1202:enemy.guardState=state.frame>=3?2:1;state.ending=state.frame>=3;break;
        case 1203:enemy.guardState=state.frame>=3?0:3;state.ending=state.frame>=3;break;
        case 1204:{
            state.targetYaw=heading(enemy.position,destination);
            // ShotCommon consumes its history draw even while the weapon's
            // source cadence is cooling down. Retain the historical target,
            // rather than predicting the player's current movement. Unlike
            // soldiers, Cyclops uses the historical feet position unchanged.
            int history=random(9);auto aim=playerHistory.empty()?destination:playerHistory[std::min<size_t>(history,playerHistory.size()-1)];
            auto from=enemy.position;from.y+=10;
            if(!sourceCollision(world,from,aim,0)&&health>0&&enemy.shotCooldown<=1e-9){
                double length=std::hypot(range(from,aim),aim.y-from.y);if(length>1){const auto& weapon=weaponDefinition(3);
                    projectiles.push_back({from,from,{(aim.x-from.x)*weapon.speed/length,(aim.y-from.y)*weapon.speed/length,(aim.z-from.z)*weapon.speed/length},weapon.lifetime,weapon.power,++shotSequence,false,3,0,-1,-1});
                    cues.push_back({Cue::Shot,3});enemy.shotCooldown=weapon.cadence;}}
            state.ending=true;break;}
        case 1205:move(state.frame<14?-15:15,0);cyclopsLastPosition=state.target;state.ending|=state.frame>=29;break;
        case 1206:{float current=sourceGameWrap(static_cast<float>(enemy.yaw*180/pi)),target=sourceGameBearing(enemy.position,destination),delta=sourceGameWrap(current-target);
            state.targetYaw=sourceGameWrap(current-(std::abs(delta)<11.2f?delta:delta/10.f))*pi/180;move(0,20);cyclopsLastPosition=state.target;state.ending|=originalPlanarDistance(state.target,destination)<1000;break;}
        case 1207:state.ending=true;break; // Original pursuit routine does not move.
        case 1208:state.targetYaw=heading(enemy.position,enemy.definition.position);move(0,20);state.ending|=originalPlanarDistance(state.target,enemy.definition.position)<300;break;
        case 1210:move(1,-15);state.ending|=state.frame>=4;break;
        case 1212:{
            enemy.guardState=4;
            // DCyclopsDead2 uses the medium blast and fire tile, not the
            // large snow plume used by emerging Akrid. Transform local X
            // through the captured body bearing, including original rounding.
            auto point=[&](int x,int y){auto side=sourceAnchorDirection(enemy.yaw+pi/2,0);auto offset=sourceAnchorMove(side,x);
                return Vec3{static_cast<float>(static_cast<float>(enemy.position.x)+offset.x),static_cast<float>(static_cast<float>(enemy.position.y)+y),static_cast<float>(static_cast<float>(enemy.position.z)+offset.z)};};
            if(state.frame==0){state.targetRoll=sourceGameWrap(static_cast<float>(enemy.roll*180/pi)+40.f)*pi/180;effects.spawn(EffectKind::MiddleExplosion,point(100,50));}
            int effect=random(10);if(effect==2||effect==4||effect==6)effects.spawn(EffectKind::FireFlash,point(effect==6?-60:0,effect==2?40:effect==4?80:70));
            auto floor=sourceGround(world,enemy.position,static_cast<int>(enemy.position.y)+150);
            if(floor){state.target.y=static_cast<int>(enemy.position.y)<static_cast<int>(*floor)-mission.footOffset?*floor-3:static_cast<int>(enemy.position.y)-50;
                cyclopsLastPosition=state.target;}
            else {state.target=cyclopsLastPosition;state.target.y=static_cast<int>(enemy.position.y)-50;}
            state.ending=state.frame>200;break;}
        case 1211:{
            enemy.guardState=5;
            if(state.frame==0){state.target.y=enemy.definition.position.y;state.upCount=0;}
            float roll=sourceGameWrap(static_cast<float>(state.targetRoll*180/pi));
            if(std::abs(roll)<10){roll=0;++state.upCount;}
            else roll+=roll<0?5.f:-5.f;
            state.targetRoll=sourceGameWrap(roll)*pi/180;
            if(state.upCount>6)state.target.y+=5;
            if(state.upCount>18){state.ending=true;enemy.guardState=2;enemy.dead=false;enemy.health=enemy.definition.life;enemy.stateTime=0;}
            break;}
        default:throw std::logic_error("Invalid recovered Cyclops action");
        }
    }
    double fraction=(state.substep+1)/3.;enemy.position=interpolate(state.from,state.target,fraction);
    enemy.yaw=interpolateAngle(state.fromYaw,state.targetYaw,fraction);
    enemy.roll=state.substep==2?state.targetRoll:interpolateAngle(state.fromRoll,state.targetRoll,fraction);
    enemy.guardTicks=enemy.guardState==4?state.frame*3+state.substep:0;state.substep=(state.substep+1)%3;
    if(state.substep==0){++state.frame;if(state.ending)state.active=false;}
}
}
