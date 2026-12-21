#include "campaign.hpp"
#include "java_random.hpp"
#include "campaign_data.hpp"
#include "source_collision.hpp"
#include "anchor_physics.hpp"
#include "enemy_death.hpp"
#include "player_shot.hpp"
#include "queen_ai.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace lp {
namespace {
constexpr double pi=3.141592653589793;
double distance(Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.z-b.z);}
double distance3(Vec3 a,Vec3 b){return std::hypot(std::hypot(a.x-b.x,a.z-b.z),a.y-b.y);}
Vec3 direction(Vec3 a,Vec3 b){Vec3 v{b.x-a.x,b.y-a.y,b.z-a.z};double length=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);return length>0?Vec3{v.x/length,v.y/length,v.z/length}:Vec3{};}
double yawTo(Vec3 from,Vec3 to){return std::atan2(to.x-from.x,from.z-to.z);}
double angle(double value){return std::remainder(value,2*pi);}
std::string cleanText(std::string text){text.erase(std::find(text.begin(),text.end(),'\0'),text.end());std::replace(text.begin(),text.end(),'|','\n');return text;}
bool hasBulletAmmo(const PlayerState& actor){
    return actor.grenades>0||std::any_of(actor.inventory.begin(),actor.inventory.end(),[](const auto& slot){return slot.type>=0&&slot.type<2&&slot.rounds>0;});
}
bool hasEnergyAmmo(const PlayerState& actor){
    return actor.heat/1000>0&&std::any_of(actor.inventory.begin(),actor.inventory.end(),[](const auto& slot){return slot.type>=2;});
}
int projectileDistance(Vec3 a,Vec3 b){
    float x=static_cast<float>(a.x)-static_cast<float>(b.x),y=static_cast<float>(a.y)-static_cast<float>(b.y),z=static_cast<float>(a.z)-static_cast<float>(b.z);
    return static_cast<int>(std::min(std::sqrt(x*x+y*y+z*z),2147483520.f));
}
EffectKind projectileSurfaceEffect(const SourceCollisionHit& hit){
    // Both DriveBullet terrain branches use TempElem.flags bit 0, not
    // the mission weather or proximity to a separate ground triangle.
    return (hit.flags&1)?EffectKind::SnowImpact:EffectKind::RockImpact;
}
std::optional<SourceCollisionHit> projectileStageHit(const CollisionWorld& world,Vec3 from,Vec3 to){
    // DriveBullet checks GROUND and then VISIBLE. Upper-ground and invisible/
    // player-only collections are not projectile obstructions; integer ties
    // retain the earlier ground (or actor) candidate.
    auto hit=sourceCollision(world,from,to,0);auto wall=sourceCollision(world,from,to,2);
    if(wall&&(!hit||projectileDistance(from,wall->position)<projectileDistance(from,hit->position)))hit=wall;return hit;
}
}
int Campaign::random(int bound){
    return javaNextInt(rng,bound);
}
void Campaign::reset(const Mission& source,const CollisionWorld& world,std::uint64_t seed){
    *this=Campaign{};mission=source;player.reset(mission,world);health=mission.life;heat=mission.heat*1000;
    for(size_t i=0;i<inventory.size();i++){auto& slot=inventory[i];slot.type=mission.weapons[i].type;
        if(slot.type>=0&&slot.type<4){auto& spec=weaponDefinition(slot.type);slot.rounds=slot.type>=2?spec.capacity:std::clamp(mission.weapons[i].rounds,0,spec.capacity);slot.magazine=std::min(slot.rounds,spec.clip);}
        else slot.type=-1;}
    activeSlot=inventory[0].type>=0?0:1;weaponType=inventory[activeSlot].type;rounds=inventory[activeSlot].rounds;magazine=inventory[activeSlot].magazine;grenades=std::max(0,mission.grenades);
    rng=javaRandomSeed(seed);
    playerHistory.assign(10,player.position);
    for(const auto& definition:mission.enemies){
        (void)enemyRig(definition.type);
        EnemyState e;e.definition=definition;e.health=definition.life;e.position=definition.position;e.worm.home=definition.position;e.spider.surface=definition.direction==11||definition.direction==12?definition.direction:10;
        // LoadEnemyData initially adds 300 for soldiers/Cyclops. A live soldier
        // subsequently uses DNevecGetElevCommon; Cyclops retains its hover.
        if(definition.type==15||definition.type==23)e.position.y+=300;
        if(definition.type==23){e.guardState=2;e.action=1200;} // SEnemyElem.isGardState defaults true.
        if(auto floor=world.ground(e.position,32767))e.position.y=definition.type==15||definition.type==23?std::max(e.position.y,*floor):*floor;
        e.definition.position=e.position;
        e.previous=e.position;e.yaw=e.previousYaw=e.drawYaw=e.previousDrawYaw=(180-definition.yaw)*pi/180;enemies.push_back(e);}
    for(auto pickup:mission.pickups){if(auto floor=world.ground(pickup.position,32767))pickup.position.y=*floor;pickups.push_back({pickup,true});}
    for(const auto& trigger:mission.triggers)triggerRemaining.push_back(trigger.lifetime);
    for(const auto& trigger:mission.triggers)triggerElapsed.push_back(trigger.parameters[5]);
    areaWaitTicks.resize(mission.triggers.size());
    for(auto definition:mission.vehicles){VehicleState state;state.definition=definition;state.position=definition.position;
        if(auto floor=world.ground(state.position,32767))state.position.y=*floor;state.previous=state.position;
        state.health=definition.life;state.heat=definition.heat*1000;state.yaw=state.previousYaw=(180-definition.yaw)*pi/180;vehicles.push_back(state);}
    for(const auto& enemy:enemies)if(enemy.definition.type==31)for(auto& vehicle:vehicles)
        if(distance(enemy.position,vehicle.position)<10)vehicle.enabled=false;
    objectInside.resize(mission.objects.size());
    posts.resize(mission.objects.size());
}
void Campaign::initializeMissionEntities(const CollisionWorld& world){
    if(ticks!=0||activeActor()!=0||coop||phase!=CampaignPhase::Playing||enemies.size()!=mission.enemies.size()||pickups.size()!=mission.pickups.size()||vehicles.size()!=mission.vehicles.size()||std::any_of(vehicles.begin(),vehicles.end(),[](const auto& vehicle){return vehicle.owner>=0;}))throw std::logic_error("Entity initialization requires a fresh unoccupied mission");
    // LoadMissonData stores masterInitPos at authored Y+500. DriveOnMain
    // copies it before its ordinary gravity pass; do not pre-snap to terrain.
    player.position=mission.spawn;player.position.y=static_cast<float>(static_cast<float>(player.position.y)+500);
    player.previous=player.attempted=player.position;
    int playerDegrees=180-mission.yaw;while(playerDegrees>=180)playerDegrees-=360;while(playerDegrees< -180)playerDegrees+=360;
    player.yaw=player.previousYaw=playerDegrees*pi/180;player.grounded=false;player.velocityY=0;
    gravityUpper=0;vehicleVerticalTicks=0;vehicleVerticalStep=0;vehicleVerticalTarget=player.position.y;vehicleVerticalGrounded=false;
    playerHistory.assign(10,player.position);
    // LoadMissonData keeps floating/above-ground pickups and suits; it only
    // raises them when the scalar floor query is higher than authored Y.
    for(size_t i=0;i<pickups.size();i++){
        auto& pickup=pickups[i];pickup.definition=mission.pickups[i];pickup.enabled=true;
        if(auto floor=sourceGround(world,pickup.definition.position,32767);floor&&pickup.definition.position.y<*floor)pickup.definition.position.y=*floor;
    }
    for(size_t i=0;i<vehicles.size();i++){
        auto& vehicle=vehicles[i];vehicle.position=mission.vehicles[i].position;
        if(auto floor=sourceGround(world,vehicle.position,32767);floor&&vehicle.position.y<*floor)vehicle.position.y=*floor;
        vehicle.previous=vehicle.position;int degrees=180-mission.vehicles[i].yaw;while(degrees>=180)degrees-=360;while(degrees< -180)degrees+=360;
        vehicle.yaw=vehicle.previousYaw=degrees*pi/180;
    }
    // All stage-object types use the query's returned Y directly, not just
    // Data Posts and not max(authored Y, floor). A miss retains authored Y.
    for(auto& object:mission.objects)if(auto floor=sourceGround(world,object.position,32767))object.position.y=*floor;
    initializeMissionEnemies(world);
}
void Campaign::initializeMissionEnemies(const CollisionWorld& world){
    if(ticks!=0||activeActor()!=0||coop||enemies.size()!=mission.enemies.size()||std::any_of(vehicles.begin(),vehicles.end(),[](const auto& vehicle){return vehicle.owner>=0;}))throw std::logic_error("Enemy initialization requires a fresh unoccupied mission");
    // LoadMissonData reads every non-rival actor at authored Y+300. Its yaw
    // field is consumed but not used for these actors; ground angles own it.
    for(auto& vehicle:vehicles)vehicle.enabled=true;
    for(size_t i=0;i<enemies.size();i++){
        auto& enemy=enemies[i];const auto& raw=mission.enemies[i];enemy.definition.type=raw.type;
        enemy.position=raw.position;enemy.position.y=static_cast<float>(static_cast<float>(enemy.position.y)+300);enemy.bodyAngles={};
        // LoadMissonData stores targetArea before its terrain query changes Y.
        Vec3 targetArea=enemy.position;
        if(raw.type==15)for(auto& vehicle:vehicles)if(vehicle.position.x==enemy.position.x){
            // Original repeats X in both comparisons: Z/Y are not tested.
            enemy.definition.type=31;vehicle.enabled=false;
        }
        if(enemy.definition.type==15||enemy.definition.type==23){
            if(auto floor=sourceGround(world,enemy.position,32767);floor&&enemy.position.y<*floor)enemy.position.y=*floor;
        }else{
            auto surface=sourceGroundSurface(world,enemy.position,32767);if(surface.height)enemy.position.y=*surface.height;if(surface.angles)enemy.bodyAngles=*surface.angles;
        }
        enemy.definition.position=enemy.previous=enemy.position;enemy.worm.home=enemy.definition.type==14?targetArea:enemy.position;
        enemy.yaw=enemy.previousYaw=enemy.drawYaw=enemy.previousDrawYaw=enemy.bodyAngles.y*pi/180;
        enemy.spider.fromAngles=enemy.spider.angles=enemy.bodyAngles;
    }
}
void Campaign::damagePlayer(int amount,int attacker,std::optional<Vec3> origin,bool heavy,std::optional<int> recordedAmount){
    bool behind=origin&&((origin->x-player.position.x)*std::sin(player.yaw)-(origin->z-player.position.z)*std::cos(player.yaw)<0);
    receivePlayerDamage(amount,attacker,behind,heavy,recordedAmount);
}
void Campaign::damagePlayerContact(int amount,Vec3 origin,bool heavy,std::optional<int> recordedAmount){
    // RespDamage ignores state 84 entirely. Bullets/blasts use different
    // entry points and CAN interrupt that get-up; do not shield them too.
    if(duel.enabled&&duel.respawnTicks[activeActor_]>0)return;
    float body=sourceGameWrap(static_cast<float>(std::remainder(player.yaw*180/pi,360.)));
    // RespDamageVital uses the original zero-initialized playerToEnemy
    // scratch vector, never assigned elsewhere, rather than playerPos.
    int bearing=static_cast<int>(mountedVehicle>=0?sourceGameBearing(origin,{}):sourceGameBearing(player.position,origin));
    float difference=sourceGameWrap(static_cast<float>(static_cast<int>(bearing-body)));
    receivePlayerDamage(amount,-1,std::abs(difference)>90,heavy,recordedAmount);
}
void Campaign::receivePlayerDamage(int amount,int attacker,bool behind,bool heavy,std::optional<int> recordedAmount){
    // Original DriveEnemyForCollisionCommon skips type 30 entirely. Only the
    // offline CPU is that immune proxy; actual online players own normal damage.
    if(duel.enabled&&duel.training&&activeActor_==1)return;
    if(duel.enabled&&duel.respawnTicks[activeActor_]>=58)return; // State 60, including its transition callback.
    if(testing.invincible){assisted=true;return;}
    if(amount<0||(amount==0&&!recordedAmount)||recordedAmount.value_or(amount)<0||health<=0||hurtTicks>0||phase!=CampaignPhase::Playing)return;
    if(duel.enabled)duel.respawnTicks[activeActor_]=0; // State 84 can be interrupted by a real hit.
    lastAttacker=attacker;
    autoRecover=false;
    // Presentation preserves pre-hit life for the active meter only. Do not
    // reuse the mechanical lifeSubTicks gate for mounted damage.
    hudHitTick=ticks;hudHitVehicle=mountedVehicle;
    hudLifeBeforeHit=mountedVehicle>=0?vehicles[mountedVehicle].health:health;
    if(mountedVehicle>=0){auto& vehicle=vehicles[mountedVehicle];vehicle.health=std::max(0,vehicle.health-amount);
        vehicleFireTicks=0; // A hurt state replaces the rider's firing action.
        // Source reaction lengths do not define ejection or pilot death.
        // ChangeRideVitalState applies its separate exit/HUD gates first.
        hitReactionAction=!vehicle.health?1040:behind?1030:1020;
        hitReactionTicks=!vehicle.health?39:behind?51:42;hurtTicks=!vehicle.health?57:behind?69:60;
        firing=walking=false;lastDamage=ticks;cues.push_back({Cue::Damage,0,activeActor_});return;}
    health=std::max(0,health-amount);damageTaken+=recordedAmount.value_or(amount);lastDamage=ticks;hurtTicks=heavy?(behind?144:114):54;
    lifeSubTicks=36; // SetConpaneLife -> twelve 100-ms subtraction frames.
    if(duel.enabled)breakDuelCombo(activeActor_);
    hitReactionTicks=health>0?(heavy?75:18):57;hitReactionAction=health>0?(heavy?28:24)+(behind?1:0):34;
    reloadTicks=grenadeTicks=chargeTicks=pickupTicks=0;pendingSwap=-1;firing=walking=false;
    cues.push_back({Cue::Damage,0,activeActor_});
    if(postAction>=0&&posts.at(postAction).activator==activeActor_&&!posts.at(postAction).rising&&!posts.at(postAction).returning)posts.at(postAction).activator=-1;
    postAction=-1;postActionTicks=0;postActionReturn=false;anchorTicks=reviveTicks=recoverTicks=0;
    anchorConnected=false;anchorPhase=AnchorPhase::Idle;anchorPhaseTicks=0;
}
bool Campaign::damageEnemy(size_t index,int power,bool ignoreDefence){
    if(index>=enemies.size()||power<0)return false;auto& e=enemies[index];
    if(e.dead||e.removed||!e.definition.enabled||e.bulletImmune()||e.definition.type==13||(e.definition.type==11&&e.action==200)||(e.definition.type==23&&e.guardState!=2&&e.guardState!=3))return false;
    // DriveEnemyForCollisionCommon latches isDum from isHit/isVitHit before
    // subtracting life. A valid fully defended hit can still notify MDT.
    e.hitPending=true;
    // DriveBullet latches awareness when the collision is accepted, even if
    // defence/integer rounding leaves no life to subtract.
    if(e.definition.type==15||e.definition.type==31)e.soldierHit=true;
    if(e.definition.type==23)e.cyclops.hit=true;
    int amount=ignoreDefence?power:power*(1000-std::clamp(e.definition.defence,0,1000))/1000;if(amount<=0)return false;
    e.health=std::max(0,e.health-amount);++hits;e.angered=3;
    if(e.definition.type==20)e.accumulatedDamage+=amount;
    if(e.definition.type==10)e.spider.alert=true;
    if(e.health==0){e.dead=true;e.deathNotified=false;e.stateTime=0;e.action=e.definition.type==15?701:102;e.worm.motion={};e.nevec={};++kills;
        if(coop&&!duel.enabled)++personalKills;
        score+=enemyPoints(e.definition.type);if(duel.enabled)awardDuel(activeActor_,enemyPoints(e.definition.type),true);
        if(e.definition.type==10){e.spider.serialFrame=0;e.spider.visual.motion.substep=0;e.spider.visual.motion.ending=false;}
        if(e.definition.type==14){e.action=502;e.worm.serialFrame=0;e.worm.active=true;e.worm.motion={};}
        if(e.definition.type==20){e.action=601;e.queen.serialFrame=0;e.queen.active=true;e.queen.visual.motion.substep=0;}
        if(e.definition.type==23){e.guardState=4;e.guardTicks=0;e.action=1212;e.cyclops={};e.cyclops.active=true;e.health=e.definition.life;}
        if(e.definition.type==12){
            e.removed=true;e.definition.enabled=0;
            int broken=e.definition.parent;
            if(broken>=0&&static_cast<size_t>(broken)<enemies.size()&&enemies[broken].definition.type==13){
                auto& debris=enemies[broken];debris.definition.enabled=1;debris.age=debris.stateTime=0;}
        }
        int drops=e.definition.type==20?0:e.definition.type==11?8:e.definition.type==12||e.definition.type==22||e.definition.type==31?5:1;
        constexpr int angles[]{-2000,-1550,-1200,-500,0,400,700,900,1400,1800};
        constexpr int speeds[]{80,120,110,105,85,95,105,100,95,90};
        constexpr int genAngles[]{0,500,300,-200,-600},genSpeeds[]{40,60,55,50,40},genUp[]{20,10,-10,15,-5};
        for(int drop=0;drop<drops;drop++){
            double yaw=0;int speed=0,up=0;
            if(e.definition.type==12){int surface=e.definition.direction==0?10:e.definition.direction;
                yaw=yawTo(e.position,player.position)+genAngles[drop]*pi/180;
                speed=(surface==10?30:0)+genSpeeds[drop];up=(surface==10?70:surface==12?10:-30)+genUp[drop];}
            else if(drops>1){yaw=angles[drop]*pi/180;speed=speeds[drop];up=speeds[(drop+3)%10];}
            for(int actor=0;actor<(duel.enabled?1:actorCount());actor++){
                ActorScope scope(*this,actor);spawnHeat(e.position,(e.definition.heat==0?40:e.definition.heat)*1000,yaw,speed,up);}
        }
    }else if(e.definition.type==11){
        e.recentDamage.emplace_back(ticks,amount);
        while(!e.recentDamage.empty()&&ticks-e.recentDamage.front().first>=60)e.recentDamage.pop_front();
        int sum=0;for(auto hit:e.recentDamage)sum+=hit.second;
        if(amount>=200&&sum>=400){e.action=210;e.stateTime=0;e.mantis.motion.substep=0;e.mantis.motion.ending=false;}
    }else if(e.definition.type==20){
        int reaction=0;
        if(amount>=200&&!e.queenStaggered){e.queenStaggered=true;int angle=static_cast<int>(queenDamageBearing(e.position,player.position));angle=static_cast<int>(queenWrap(static_cast<float>(static_cast<int>(angle-static_cast<float>(e.yaw*180/pi)))));reaction=angle>=-90&&angle<=90?608:609;}
        else if(!e.queenDown&&e.accumulatedDamage>e.health/2){e.queenDown=true;e.accumulatedDamage=0;reaction=614;}
        if(reaction){e.action=reaction;e.stateTime=0;e.queen.serialFrame=0;e.queen.active=true;e.queen.visual.motion.substep=0;}
    }
    return true;
}
void Campaign::eventChain(size_t index,int depth){
    if(index>=mission.events.size()||depth>=64)throw std::runtime_error("Invalid/cyclic mission event chain");
    const auto& event=mission.events[index];
    int next=event.next;
    switch(event.type){
    case 0:break;
    case 1:{auto text=cleanText(event.text);if(!text.empty()){dialogue.push_back(text);dialogueFaces.push_back(event.parameters[0]==2?std::clamp(event.parameters[1],0,3):-1);}break;}
    case 2:if(event.parameters[0])pendingSuccess=true;else pendingFailure=true;break;
    case 3:{int index=event.parameters[0];if(index<0||static_cast<size_t>(index)>=enemies.size())throw std::runtime_error("Invalid scripted enemy index");
        auto& enemy=enemies[index];
        if(enemy.definition.type==14){
            // Original procEvent does not restart the current worm action, move
            // an already live worm, clear its death signal or cancel a reservation.
            if(event.parameters[1]==1){enemy.reservedSpawn=true;enemy.health=enemy.definition.life;enemy.worm.frozen=false;}
            else enemy.definition.enabled=0;
            break;
        }
        enemy.definition.enabled=event.parameters[1]!=0;enemy.reservedSpawn=false;
        if(enemy.definition.enabled){enemy.dead=enemy.removed=enemy.deathNotified=false;enemy.health=enemy.definition.life;enemy.age=enemy.stateTime=0;
            enemy.impactTick=-1;
            enemy.recentDamage.clear();enemy.accumulatedDamage=0;enemy.queenStaggered=enemy.queenDown=false;enemy.shotCooldown=0;enemy.shotSide=0;
            enemy.action=enemy.definition.type==11?200:enemy.definition.type==10?104:0;enemy.position=enemy.previous=enemy.definition.position;
            enemy.soldierAlert=enemy.soldierHit=enemy.soldierMoving=false;enemy.soldierLook=enemy.soldierAimHistory=0;enemy.soldierWalkFrames=0;
            enemy.nevec={};
            enemy.mantis={};
            enemy.queen={};
            enemy.drawYaw=enemy.previousDrawYaw=enemy.yaw;
            enemy.suit={};
            enemy.worm.motion={};enemy.worm.active=false;enemy.worm.serialFrame=0;enemy.worm.ignoreBullets=enemy.worm.frozen=false;
            enemy.spider.visual.motion.substep=0;enemy.spider.visual.motion.ending=false;enemy.spider.serialFrame=0;
            // procEvent reserves ordinary actors; DriveEnemy admits them only
            // after the player is >1400 units from the authored spawn. Mantis
            // arrival is handled by its separate entrance sequence.
            if(enemy.definition.type!=11){enemy.definition.enabled=0;enemy.reservedSpawn=true;}}
        break;}
    case 4:{int pickup=event.parameters[0];for(int id=0;id<actorCount();id++){auto& owned=actor(id).pickups;if(pickup<0||static_cast<size_t>(pickup)>=owned.size())throw std::runtime_error("Invalid scripted pickup index");owned[pickup].enabled=event.parameters[1]!=0;}break;}
    case 6:{int index=event.parameters[0];if(index<0||static_cast<size_t>(index)>=mission.objects.size())throw std::runtime_error("Invalid scripted object index");
        mission.objects[index].enabled=event.parameters[1]==1;break;}
    case 7:if(event.parameters[0]==1)mission.music=event.parameters[1];
        else if(event.parameters[0]==0&&event.parameters[1]>=0&&event.parameters[1]<25)cues.push_back({Cue::SourceEffect,event.parameters[1],-1});break;
    case 28:break; // Original procEvent is an unconditional nextEvent here.
    case 20:case 22:{
        int flag=event.parameters[0];if(flag<1||flag>32)throw std::runtime_error("Invalid event flag");auto mask=1u<<(flag-1);
        if(event.type==20){if(event.parameters[1])eventFlags|=mask;else eventFlags&=~mask;}
        else if((eventFlags&mask)==0)next=event.parameters[5];break;}
    default:throw std::runtime_error("Unsupported campaign event type "+std::to_string(event.type));
    }
    if(next>0)eventChain(index+next,depth+1);
    else if(next<0){auto number=-next;auto it=std::find_if(mission.events.begin(),mission.events.end(),[&](const auto& e){return e.number==number;});
        if(it==mission.events.end())throw std::runtime_error("Missing named mission event");eventChain(static_cast<size_t>(it-mission.events.begin()),depth+1);}
}
std::optional<int> Campaign::campaignSecondsLeft()const{
    if(duel.enabled)return {};
    std::optional<int> remaining;
    for(size_t i=0;i<mission.triggers.size();++i){
        const auto& trigger=mission.triggers[i];
        if(trigger.type==8&&trigger.parameters[0]>0&&triggerRemaining[i]!=0)
            remaining=static_cast<int>(std::max(0LL,(10LL*trigger.parameters[0]-triggerElapsed[i])/10));
    }
    return remaining;
}
void Campaign::triggers(const CollisionWorld& world){
    bool sourceUpdate=(ticks-1)%3==0;
    bool empty=!enemies.empty()&&std::all_of(enemies.begin(),enemies.end(),[](const auto& e){return !e.reservedSpawn&&(e.definition.type==13||!e.definition.enabled);});
    // OllEnemyDeadCheck asserts its latch on the third empty source call,
    // including the call that first observes the final disabled actor. Keep
    // the stored counter in native ticks, but advance only on source calls.
    if(sourceUpdate)emptyEnemyTicks=empty?std::clamp(emptyEnemyTicks,0,6)+3:0;
    bool allDead=emptyEnemyTicks>=9;
    for(size_t i=0;i<mission.triggers.size();i++){
        if(triggerRemaining[i]==0)continue;const auto& trigger=mission.triggers[i];bool fire=false;
        switch(trigger.type){
        case 1:fire=allPlayersDown();break;
        case 2:if(emptyTime+1e-8>=8.2){
            fire=true;for(int id=0;id<actorCount();id++){const auto& owned=actor(id);if(owned.health<=0)continue;
                if(hasBulletAmmo(owned)||hasEnergyAmmo(owned))fire=false;
                // Native co-op must not fail a living partner who can still
                // fight in their owned suit. Parked suits do not count as ammo.
                if(coop&&owned.mountedVehicle>=0){const auto& vehicle=vehicles.at(owned.mountedVehicle);
                    if(vehicle.enabled&&vehicle.health>0&&vehicle.heat>0&&(vehicle.missiles[0]>0||vehicle.missiles[1]>0))fire=false;}}
            }break;
        case 3:for(int id=0;id<actorCount();id++)fire|=actor(id).health>0&&actor(id).heat/1000>trigger.parameters[0];break;
        case 4:if(!sourceUpdate)break;
            if(trigger.parameters[0]==5)fire=allDead;else if(trigger.parameters[0]==2)fire=kills>=trigger.parameters[2];
            else if(trigger.parameters[0]==0||trigger.parameters[0]==1){int index=trigger.parameters[1];
                if(index<0||static_cast<size_t>(index)>=enemies.size())throw std::runtime_error("Invalid enemy death trigger index");
                auto& enemy=enemies[index];
                if(trigger.parameters[0]==0){fire=enemy.hitPending;if(fire)enemy.hitPending=false;}
                else {fire=enemy.definition.type==14?enemy.worm.deadSignal:enemy.dead&&(enemy.definition.type==12||enemy.definition.type==23||enemy.removed)&&!enemy.deathNotified;
                    if(fire){enemy.deathNotified=true;if(enemy.definition.type==14)enemy.worm.deadSignal=false;}}}
            break;
        case 7:{
            if(trigger.parameters[0]!=1){int vehicle=trigger.parameters[1];
                if(!sourceUpdate)break;
                if(vehicle<0||static_cast<size_t>(vehicle)>=vehicles.size())throw std::runtime_error("Invalid vehicle trigger");fire=vehicles[vehicle].entered;
                // enableCoop appends one native-only copy of an authored
                // mandatory single suit. Either player's entry satisfies that
                // original MDT objective; unrelated authored indices stay distinct.
                if(coop&&!duel.enabled&&vehicle==0&&mission.vehicles.size()==1&&vehicles.size()==2)
                    fire|=vehicles[1].entered;
                break;}
            int object=trigger.parameters[1];
            if(object<0||static_cast<size_t>(object)>=mission.objects.size())throw std::runtime_error("Invalid trigger object index");
            const auto& o=mission.objects[object];bool inside=false;
            // procEvent type 6 changes only isEnable. A disabled object's
            // procTrigger branch does nothing: its entry latch is retained.
            if(!o.enabled)break;
            if(o.enabled){if(o.type==1)inside=posts[object].active;
                else for(int id=0;id<actorCount();id++){const auto& owned=actor(id);if(owned.health<=0)continue;
                    if(o.type==4)inside|=distance(owned.player.position,o.position)<areaTriggerRadius(missionKey,o);
                    else if(o.type==5)inside|=distance(owned.player.position,o.position)>o.range*8;
                    else if(o.type==6)inside|=owned.wallHit;}}
            // 8-6's area objects only deliver radio hints. They are not
            // exits and must not require (or teleport) both players.
            if(coop&&!duel.enabled&&o.type==4&&missionKey!="8-6")inside=coopAreaReady(world,i,object);
            fire=inside&&!objectInside[object];objectInside[object]=inside;break;
        }
        case 6:fire=!vehicles.empty()&&std::all_of(vehicles.begin(),vehicles.end(),[](const auto& vehicle){return vehicle.heat<=0;});break;
        case 8:if(ticks%3==0&&!(std::any_of(enemies.begin(),enemies.end(),[](const auto& enemy){return enemy.definition.type==20&&enemy.dead;})))fire=++triggerElapsed[i]>trigger.parameters[0]*10;break;
        default:throw std::runtime_error("Unsupported campaign trigger type "+std::to_string(trigger.type));
        }
        if(fire){
            // triggerToEvent decrements even unlimited (negative) counters.
            // Preserve Java int wrap without invoking C++ signed overflow.
            triggerRemaining[i]=triggerRemaining[i]==std::numeric_limits<int>::min()?std::numeric_limits<int>::max():triggerRemaining[i]-1;
            eventChain(static_cast<size_t>(trigger.area));if(trigger.type==2)emptyTime=0;if(trigger.type==8)triggerElapsed[i]=0;}
    }
    if(pendingFailure){phase=CampaignPhase::Failed;dialogue.clear();dialogueFaces.clear();cues.push_back(Cue::Failure);}
    else if(!dialogue.empty())phase=CampaignPhase::Dialogue;
    else if(pendingSuccess){phase=CampaignPhase::Success;missionCompleted=true;cues.push_back(Cue::Success);}
}
void Campaign::acknowledge(){
    if(phase==CampaignPhase::Dialogue){if(!dialogue.empty())dialogue.pop_front();if(!dialogueFaces.empty())dialogueFaces.pop_front();if(dialogue.empty()){
        phase=pendingFailure?CampaignPhase::Failed:pendingSuccess?CampaignPhase::Success:CampaignPhase::Playing;
        if(phase==CampaignPhase::Success){missionCompleted=true;cues.push_back(Cue::Success);}}}
    else if(phase==CampaignPhase::Success||phase==CampaignPhase::Failed)phase=CampaignPhase::Menu;
}
void Campaign::acquireTarget(const CollisionWorld& world){
    target=-1;if(manualAim)return;
    if((ticks-1)%3==0&&autoAim.lastTick!=ticks){
        autoAim.lastTick=ticks;bool mounted=mountedVehicle>=0;double yaw=player.yaw+cameraYawOffset,back=firstPerson?0:mounted?800:525;
        Vec3 camera{player.position.x-std::sin(yaw)*back,player.position.y+(mounted?430:firstPerson?200:240),player.position.z+std::cos(yaw)*back};
        Vec3 head=player.position;head.y+=201;if(auto wall=world.raycast(head,camera))camera=interpolate(head,camera,std::max(.05,*wall-.04));
        std::vector<AimRequest> candidates;for(size_t i=0;i<enemies.size();i++){
            const auto& enemy=enemies[i];if(enemy.dead||enemy.removed||!enemy.definition.enabled||enemy.bulletImmune()||enemy.definition.type==13)continue;
            auto point=authoredAimPoint(enemy);if(!point)continue;
            int range=enemy.definition.type==20?6000:enemy.definition.type==12?2600:enemy.definition.type==15||enemy.definition.type==23?2000:enemy.definition.type==22||enemy.definition.type==31?3500:2500;
            double horizontal=distance(player.position,*point),vertical=point->y-player.position.y;
            if(projectileDistance(player.position,*point)>range||std::abs(std::atan2(vertical,horizontal))>24*pi/180||std::abs(angle(yawTo(camera,*point)-yaw))>pi/6)continue;
            candidates.push_back({static_cast<int>(i),0,*point});
        }
        bool resetRounded=!controlTypeB||(enemies.size()>=28&&enemies[27].definition.enabled);
        autoAim.update(candidates,camera,std::exchange(autoAim.cyclePending,false),resetRounded);
    }
    if(const auto* locked=autoAim.locked();locked&&locked->enemy>=0&&locked->enemy<static_cast<int>(enemies.size())){
        const auto& enemy=enemies[locked->enemy];if(!enemy.dead&&!enemy.removed&&enemy.definition.enabled)target=locked->enemy;
    }
}
std::optional<Vec3> Campaign::authoredAimPoint(const EnemyState& enemy)const{
    auto position=enemy.position;position.y-=150;
    if(enemy.definition.type==10){
        if(!hitTracks.contains(10))return {}; // Assetless fixtures have no invented authored target.
        auto [action,frame]=enemy.animation(0);auto points=hitTracks.sample(10,action,frame,position,enemy.yaw+pi);
        if(points.size()<2)throw std::runtime_error("Spider authored target point is missing");return points[1];
    }
    switch(enemy.definition.type){case 11:position.y+=300;break;case 12:position.y+=100;break;case 14:position.y-=50;break;case 20:position.y+=400;break;case 15:position.y+=70;break;
        case 22:case 31:position.y+=170;break;case 23:position.y+=50;break;default:return {};}
    return position;
}
Campaign::AimSolution Campaign::aimSolution(const CollisionWorld& world,Vec3 position,double yaw,double pitch,bool mounted)const{
    const auto camera=playerCamera(position,yaw,pitch,firstPerson,mounted,world);
    AimSolution result;result.eye=camera.eye;result.viewTarget=camera.target;
    result.point={camera.eye.x+std::sin(yaw)*std::cos(pitch)*4096,camera.eye.y+std::sin(pitch)*4096,camera.eye.z-std::cos(yaw)*std::cos(pitch)*4096};
    if(target>=0)if(const auto* lock=autoAim.locked()){result.point=lock->position;result.locked=true;}
    result.start=playerShotStart(position,camera.eye,result.point,mounted);
    if(duel.enabled&&!manualAim){const auto& opponent=actor(1-activeActor_);double bearing=std::abs(angle(yawTo(position,opponent.player.position)-yaw));
        auto center=opponent.player.position;center.y+=200;
        if(opponent.health>0&&bearing<pi/9&&distance(position,center)<4096&&!world.raycast(result.start,center)&&
            (!result.locked||distance(position,center)<distance(position,result.point))){result.point=center;result.locked=result.rival=true;}}
    result.start=playerShotStart(position,camera.eye,result.point,mounted);
    return result;
}
void Campaign::shoot(const CollisionWorld& world,int charge){
    if(weaponType<0||reloadTicks>0||pickupTicks>0||attackCooldown>1e-9)return;
    const auto& spec=weaponDefinition(weaponType);
    if((weaponType<2&&(rounds<=0||magazine<=0))||heat<spec.heatCost)return;
    double shotYaw=player.yaw+cameraYawOffset;
    const auto aim=aimSolution(world,player.position,shotYaw,aimPitch,false);auto start=aim.start,end=aim.point;
    auto d=direction(start,end);projectiles.push_back({start,start,{d.x*spec.speed,d.y*spec.speed,d.z*spec.speed},spec.lifetime,spec.power,++shotSequence,false,weaponType,charge,activeActor_});
    effects.flashFoot(muzzleEffect(weaponType),playerFootMuzzle(player.position,shotYaw),activeActor_);
    if(weaponType<2){--rounds;--magazine;}heat-=spec.heatCost;++shots;attackCooldown=spec.cadence;lastShotWeapon=weaponType;cues.push_back({Cue::Shot,weaponType,activeActor_});(void)world;
}
std::optional<Vec3> Campaign::enemyHitFlash()const{
    // DrawEntryCommon overwrites one shared slot in ascending enemy order.
    // Presentation uses the last enabled hit in the current source frame.
    if(phase!=CampaignPhase::Playing)return {};
    for(auto it=enemies.rbegin();it!=enemies.rend();++it)
        if(it->definition.enabled&&!it->removed&&it->impactTick>0&&(it->impactTick-1)/3==(ticks-1)/3)
            return it->impactPosition;
    return {};
}
void Campaign::updateProjectiles(const CollisionWorld& world){
    auto hitEnemy=[&](size_t index,Vec3 position,int power){
        auto& enemy=enemies[index];
        if(enemy.dead||enemy.removed||!enemy.definition.enabled||enemy.definition.type==13||enemy.bulletImmune())return;
        bool fresh=enemy.impactTick<=0||(enemy.impactTick-1)/3!=(ticks-1)/3;
        enemy.impactTick=ticks;enemy.impactPosition=position;
        int type=enemy.definition.type;
        if(fresh&&(type==11||type==12||type==20)){
            // Damage processing's species splash is separate from the
            // shared additive hit flash; move it 150 units toward the attacker.
            auto toward=direction(enemy.position,player.position);
            effects.spawn(EffectKind::AkridSplash,{position.x+toward.x*150,position.y+toward.y*150,position.z+toward.z*150});
        }
        damageEnemy(index,power);
    };
    for(auto& p:projectiles){
        if(p.remaining<=0)continue;p.previous=p.position;
        ActorScope shooter(*this,p.owner<0?0:p.owner);
        auto blastPlayers=[&](bool charged=false){for(int id=0;id<actorCount();id++)if(p.owner<0||id==p.owner||friendlyFire){
            ActorScope victim(*this,id);damagePlayerBlast(p.position,p.owner,charged);}};
        if(p.grenade){
            int chapter=missionKey.empty()?1:missionKey.front()-'0';
            auto next=advanceGrenade(p.flight,p.position,world,chapter);p.position=next.position;
            p.remaining=next.expired?0:(63-p.flight.ticks)*tickSeconds;
            if(next.detonate){cues.push_back({Cue::Grenade,0,p.owner});blasts.push_back({p.position,.4});
                for(size_t i=0;i<enemies.size();i++)if(enemyBlastIntersection(enemies[i],p.position,800))hitEnemy(i,enemies[i].position,p.power);
                blastPlayers();}
            continue;
        }
        p.position={p.position.x+p.velocity.x*tickSeconds,p.position.y+p.velocity.y*tickSeconds,p.position.z+p.velocity.z*tickSeconds};
        p.remaining=std::max(0.,p.remaining-tickSeconds);
        // Timer exhaustion only releases the original bullet slot. Collision
        // is still tested on that last update; only a hit can emit effects.
        if(p.remaining<1e-9)p.remaining=0;
        bool charged=p.weapon==2&&chargedEnergy(p.charge),explosive=p.weapon==1||charged;
        auto explosion=charged?EffectKind::ChargedExplosion:EffectKind::Explosion;
        if(p.owner<0){auto obstruction=projectileStageHit(world,p.previous,p.position);int nearest=std::numeric_limits<int>::max(),target=-1;Vec3 hitPosition{};
            for(int id=0;id<actorCount();id++){const auto& owned=actor(id);if(id==p.team)continue;
                if(auto hit=playerProjectileIntersection(owned,p.previous,p.position);hit&&projectileDistance(p.previous,*hit)<nearest){nearest=projectileDistance(p.previous,*hit);hitPosition=*hit;target=id;}}
            if(obstruction&&projectileDistance(p.previous,obstruction->position)<nearest){target=-1;nearest=projectileDistance(p.previous,obstruction->position);}
            if(target>=0){p.position=hitPosition;if(!explosive){ActorScope victim(*this,target);damagePlayer(p.power,-1,p.previous);}p.remaining=0;}
            else if(obstruction){p.position=obstruction->position;p.remaining=0;}
            if(target>=0||obstruction){
                if(explosive){effects.spawn(explosion,p.position);blastPlayers(charged);}
                else if(target<0)effects.spawn(projectileSurfaceEffect(*obstruction),p.position);
            }
            continue;
        }
        auto obstruction=projectileStageHit(world,p.previous,p.position);int nearest=std::numeric_limits<int>::max(),enemy=-1,otherPlayer=-1;Vec3 hitPosition{};
        for(size_t i=0;i<enemies.size();i++){
            const auto& e=enemies[i];if(e.dead||e.removed||!e.definition.enabled||e.definition.type==13)continue;
            if(auto hit=enemyIntersection(e,p.previous,p.position);hit&&hit->priority<nearest){
                nearest=hit->priority;hitPosition=hit->position;enemy=static_cast<int>(i);}}
        if(friendlyFire)for(int id=0;id<actorCount();id++)if(id!=p.owner){const auto& owned=actor(id);
            if(auto hit=playerProjectileIntersection(owned,p.previous,p.position);hit&&projectileDistance(p.previous,*hit)<nearest){nearest=projectileDistance(p.previous,*hit);hitPosition=*hit;otherPlayer=id;enemy=-1;}}
        if(obstruction&&projectileDistance(p.previous,obstruction->position)<nearest){enemy=otherPlayer=-1;}
        if(otherPlayer>=0){p.position=hitPosition;
            if(!explosive){ActorScope victim(*this,otherPlayer);damagePlayer(p.power,p.owner,p.previous);}
            p.remaining=0;}
        else if(enemy>=0){p.position=hitPosition;
            if(!explosive)hitEnemy(enemy,p.position,p.power);
            p.remaining=0;}
        else if(obstruction){p.position=obstruction->position;
            if(!explosive)effects.spawn(projectileSurfaceEffect(*obstruction),p.position);p.remaining=0;}
        if((otherPlayer>=0||enemy>=0||obstruction)&&explosive){
            effects.spawn(explosion,p.position);cues.push_back({Cue::Grenade,0,p.owner});
            int power=p.weapon==1?1450:2400;
            for(size_t i=0;i<enemies.size();i++)if(enemyBlastIntersection(enemies[i],p.position,800))hitEnemy(i,enemies[i].position,power);
            // BombCollisionCommon/2 deal 300 to a player/suit, independent of
            // enemy blast power. Charged energy has a 500-unit player radius
            // and on-foot owner immunity; a mounted owner is still vulnerable.
            blastPlayers(charged);
        }
    }
    std::erase_if(projectiles,[](const auto& p){return p.remaining<=0;});
}
void Campaign::updateEnemies(const CollisionWorld& world){
    // Each 8-6 reinforcement must be admitted to produce a death flag.
    // The solo distance gate can hold a wave forever when the other co-op
    // player is defending its spawn. These actors enter on the script cue.
    const bool scriptedFinale=coop&&!duel.enabled&&missionKey=="8-6";
    for(auto& enemy:enemies)if(enemy.reservedSpawn){
        if(enemy.definition.type==14&&(ticks-1)%3!=0)continue;
        if(enemy.definition.type==14&&enemy.definition.enabled){enemy.reservedSpawn=false;continue;}
        bool safe=true;if(!scriptedFinale)for(int id=0;id<actorCount();id++)if(actor(id).health>0&&originalDecisionDistance(actor(id).player.position,enemy.definition.position)<=1400)safe=false;
        if(safe){enemy.reservedSpawn=false;enemy.definition.enabled=1;enemy.position=enemy.previous=enemy.definition.position;enemy.impactTick=-1;
            if(enemy.definition.type==14){enemy.health=enemy.definition.life;enemy.dead=enemy.removed=false;enemy.worm.frozen=false;enemy.worm.deferOrder=true;}}}
    // CollisionEnemiesAndPlayer observes the preceding source pose/ignore latch
    // before the next enemy action changes it. Native peers are independent.
    for(auto& enemy:enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&(enemy.definition.type==10||enemy.definition.type==12))
        smallAkridContact(enemy,(ticks-1)%3==0);
    for(auto& enemy:enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type==14)
        wormContact(enemy,(ticks-1)%3==0);
    updateGenerators();
    // DriveEnemyOrderCommon precedes every actor's execution. Freeze the
    // target context and choose recovered mantis/humanoid orders against the same
    // pre-movement positions, before any ShotCommon consumes history RNG.
    std::vector<int> targets;targets.reserve(enemies.size());
    for(auto& e:enemies){
        // Original guardian Army stays zero, independent of its post's color.
        // A shared native world selects the nearest player for neutral actors.
        targets.push_back(nearestLivingActor(e.position));
        e.previous=e.position;e.previousYaw=e.yaw;e.previousDrawYaw=e.drawYaw;e.previousRoll=e.roll;if(e.removed||!e.definition.enabled)continue;
        e.age+=tickSeconds;e.stateTime+=tickSeconds;e.angered=std::max(0.0,e.angered-tickSeconds);
    }
    for(size_t i=0;i<enemies.size();i++){
        auto& e=enemies[i];if(e.removed||!e.definition.enabled)continue;
        ActorScope scope(*this,targets[i]);
        if(e.definition.type==23)orderCyclops(e);
        else if(!e.dead){if(e.definition.type==10)orderSpider(e);else if(e.definition.type==20)orderQueen(e);else if(e.definition.type==14)orderWorm(e);else if(e.definition.type==11)orderMantis(e);else if(e.definition.type==15)orderNevec(e);else if(e.definition.type==22)orderNewSuit(e);else if(e.definition.type==31)orderOldSuit(e);}
    }
    for(size_t i=0;i<enemies.size();i++){
        auto& e=enemies[i];if(e.removed||!e.definition.enabled)continue;
        ActorScope scope(*this,targets[i]);
        if(e.definition.type==23){updateCyclops(e,world);continue;}
        if(e.dead){
            if(e.definition.type==10){updateSpider(e,world);continue;}
            if(e.definition.type==15){if(!soldierDeathSample(e.stateTime).enabled){e.removed=true;e.definition.enabled=0;}continue;}
            if(e.definition.type==22||e.definition.type==31){
                int elapsed=static_cast<int>(std::clamp(std::floor((e.stateTime-tickSeconds)*30+1e-6),0.,75.)),frame=elapsed/3;
                if(elapsed%3==0)if(auto point=enemySuitDeathExplosion(e.definition.type,frame,e.position,e.yaw))effects.spawn(EffectKind::Explosion,*point);
                // isEnable becomes false on source frame 24/11, before the
                // action's nominal 25/13-frame dispatch duration ends.
                if(frame>=(e.definition.type==22?24:11)){e.removed=true;e.definition.enabled=0;}
                continue;
            }
            if(e.definition.type==14){updateWorm(e,world);continue;}
            if(e.definition.type==20){updateQueen(e,world);continue;}
            if(e.definition.type==11&&e.stateTime-tickSeconds+1e-9<.5&&e.stateTime+1e-9>=.5)
                cues.push_back({Cue::SourceEffect,21,-1});
            if(e.stateTime>=enemyRig(e.definition.type).deathSeconds){e.removed=true;e.definition.enabled=0;}continue;}
        if(e.definition.type==12){if((ticks-1)%3==0)e.spider.ignoreBullets=false;continue;}
        if(e.definition.type==13)continue;
        if(e.definition.type==11){updateMantis(e,world);authoredContact(e);continue;}
        if(e.definition.type==14){updateWorm(e,world);continue;}
        if(e.definition.type==15||e.definition.type==22||e.definition.type==31){updateSoldier(e,world);continue;}
        if(e.definition.type==20){updateQueen(e,world);authoredContact(e);continue;}
        if(e.definition.type==10)updateSpider(e,world);

    }
}
void Campaign::tick(const CollisionWorld& world,const CampaignInput& input,const CampaignInput& partnerInput){
    if(activeActor_!=0)throw std::logic_error("World tick requires primary context");
    if(phase==CampaignPhase::Menu)return;
    if(armClockTicks==std::numeric_limits<int>::max())throw std::runtime_error("Weapon clock exhausted");
    bool armBoundary=armClockTicks++%3==0;
    auto advanceArms=[&](){if(armBoundary)for(auto& enemy:enemies)if(enemy.definition.type==22||enemy.definition.type==31)
        for(auto& arm:enemy.suit.arms)finishSuitArmFrame(arm,enemy.definition.enabled!=0);};
    // GameProc's weapon tail advances only the currently occupied suit.
    // Close the complete 100-ms source frame AFTER requests/transfers; parked
    // arms freeze, while their rider's independent action state is discarded.
    auto advanceVehicleArms=[&](){if(armClockTicks%3==0)for(auto& vehicle:vehicles)if(vehicle.owner>=0)
        for(auto& cooldown:vehicle.cooldown)cooldown=std::max(0.,cooldown-.1);};
    if(phase!=CampaignPhase::Playing){
        if(phase==CampaignPhase::Success&&!duel.enabled&&(input.pressed&Back)){
            returnToArea=true;acknowledge();
        }else if(coop&&!duel.enabled&&phase!=CampaignPhase::Dialogue){
            if(input.pressed&(Confirm|Attack)){if(coopDebrief)acknowledge();else coopDebrief=true;}
        }else if((input.pressed|partnerInput.pressed)&(Confirm|Attack))acknowledge();
        advanceArms();
        effects.tickMuzzles();
        for(int id=0;id<actorCount();id++){auto& owned=actor(id);owned.attackCooldown=std::max(0.,owned.attackCooldown-tickSeconds);owned.grenadeCooldown=std::max(0.,owned.grenadeCooldown-tickSeconds);}
        advanceVehicleArms();
        for(auto& enemy:enemies)if(enemy.definition.enabled&&(enemy.definition.type==15||enemy.definition.type==23))enemy.shotCooldown=std::max(0.,enemy.shotCooldown-tickSeconds);
        for(int id=0;id<actorCount();id++){auto& owned=actor(id);if(owned.health<=0&&owned.hitReactionAction==34&&owned.hitReactionTicks>0)--owned.hitReactionTicks;}
        for(int id=0;id<actorCount();id++){auto& owned=actor(id);owned.player.previous=owned.player.position;owned.player.previousYaw=owned.player.yaw;}return;}
    ++ticks;seconds=ticks*tickSeconds;
    for(auto& blast:blasts)blast.remaining-=tickSeconds;std::erase_if(blasts,[](const auto& b){return b.remaining<=0;});
    effects.tick(world);
    auto guestInput=duel.enabled&&duel.training?rivalPilot(world):partnerInput;
    for(int id=0;id<actorCount();id++){ActorScope scope(*this,id);applyTesting();
        if(advanceDuelRespawn(world))continue;
        if(health<=0){pendingSwap=-1;pickupTicks=0;if(hitReactionAction==34&&hitReactionTicks>0)--hitReactionTicks;
            player.previous=player.position;player.previousYaw=player.yaw;walking=firing=false;
            // Incapacitation forbids input, not gravity. A destroyed airborne
            // suit must not leave its downed pilot permanently out of reach.
            if(coop&&!duel.enabled&&mountedVehicle<0){player.attempted=player.position;drivePlayerHeight(world);}continue;}
        tickPlayer(world,id==0?input:guestInput);inventory[activeSlot]={weaponType,rounds,magazine};}
    if(exploration){advanceArms();advanceVehicleArms();for(int id=0;id<actorCount();id++)if(actor(id).lifeSubTicks>0)--actor(id).lifeSubTicks;return;}
    updateProjectiles(world);updateEnemies(world);
    // Original GameProc updates enabled suit weapons after drawing, including
    // visible dying suits and non-firing actions. Disabled slots keep counters.
    advanceArms();
    bool bullets=false;
    for(int id=0;id<actorCount();id++){ActorScope scope(*this,id);updateHeat(world);updateVitality();applyTesting();if(health<=0)continue;
        bullets|=hasBulletAmmo(*this);}
    // procTrigger increments BullDeadCnt on its 10-Hz clock while ordinary
    // ammunition/grenades are empty, even with an energy weapon available.
    // It tests resources and resets on the 82nd call. Refilling pauses, rather
    // than clears, the partial count. Do not invent a 20-T-ENG failure threshold.
    bool ammoTrigger=false;for(size_t i=0;i<mission.triggers.size();i++)ammoTrigger|=mission.triggers[i].type==2&&triggerRemaining[i]!=0;
    if(ammoTrigger&&ticks%3==0&&!bullets)emptyTime+=.1;
    processCpuPostSignal();
    auto rewardDataPost=[&](int activator){
        for(int id=0;id<actorCount();++id)if(id==activator||(coop&&!duel.enabled)){
            auto& recipient=actor(id);
            recipient.heat=static_cast<int>(std::min<long long>(std::numeric_limits<int>::max(),static_cast<long long>(recipient.heat)+200000));
        }
    };
    for(auto& post:posts)if(post.rising){
        if(++post.raiseTicks>=72){post.raiseTicks=72;post.rising=false;
            int recipientId=post.activator;bool reward=recipientId>=0&&post.owner==recipientId;
            completePost(post);
            if(reward){rewardDataPost(recipientId);cues.push_back({Cue::DataPost,0,recipientId});}
            else cues.push_back({Cue::SourceEffect,4,-1});
            // Auto-rise has priority but does not reset the pending return's
            // original State 0/1. Rebase its clock to the newly raised pose.
            if(post.returning){post.returnStart=72;post.returnTicks=0;continue;}
            post.active=true;}}
        else if(post.returning){
            bool finished=advancePostReturn(post);
            if(finished&&post.activator>=0&&post.owner==post.activator){
                rewardDataPost(post.activator);
                // DriveDataPost's return branch has no PlaySE(4).
            }if(finished)post.activator=-1;}
    for(int id=0;id<actorCount();id++){ActorScope scope(*this,id);applyTesting();if(lifeSubTicks>0)--lifeSubTicks;}
    if(duel.enabled)updateDuel(world);else{
        triggers(world);
        if(emptyTime+1e-8>=8.2)emptyTime=0;
        if(coop&&allPlayersDown()&&phase==CampaignPhase::Playing){phase=CampaignPhase::Failed;pendingFailure=true;cues.push_back(Cue::Failure);}}
    advanceVehicleArms();
}
CampaignInput Campaign::prioritizeActions(CampaignInput controls)const{
    // DriveReqForManByUser resolves only one request: post, reload, pickup,
    // anchor, then grenade. Do not let a lower-priority action fire in the same
    // update, or interrupt an already committed weapon/traversal action.
    constexpr std::uint32_t requests=Attack|Reload|Pickup|Anchor|Grenade|QuickTurn;
    // The original uses getPadDown for these requests, not getPadShot. Promote
    // them locally, without changing edge queues, recorded input or other actions.
    controls.pressed|=controls.held&(Anchor|Grenade);
    auto suppress=[&](std::uint32_t bits){controls.pressed&=~bits;controls.held&=~bits;};
    if(mountedVehicle<0){
        bool revival=false;
        if((controls.pressed&Pickup)&&coop&&!duel.enabled){const auto& partner=actor(1-activeActor_);revival=partner.health<=0&&
            std::abs(partner.player.position.x-player.position.x)<=350&&std::abs(partner.player.position.y-player.position.y)<=350&&std::abs(partner.player.position.z-player.position.z)<=350;}
        if(reloadTicks||pickupTicks||grenadeTicks||anchorTicks||postAction>=0)suppress(requests);
        else if(revival)suppress(requests&~Pickup); // Native one-press rescue, before automatic reload.
        else if((controls.pressed&Pickup)&&nearbyPost()>=0)suppress(requests&~Pickup);
        else if(((controls.held|controls.pressed)&Attack)&&nearbyPost()>=0)suppress(requests&~Attack);
        else if(weaponType>=0&&weaponType<2&&rounds>0&&
            (magazine==0||((controls.pressed&Reload)&&magazine<weaponDefinition(weaponType).clip)))suppress(requests&~Reload);
        else if(controls.pressed&Pickup){
            bool available=inventory[activeSlot^1].type>=0||nearbyPickup()>=0;
            if(coop&&!duel.enabled){const auto& partner=actor(1-activeActor_);if(partner.health<=0&&std::abs(partner.player.position.x-player.position.x)<=350&&
                std::abs(partner.player.position.y-player.position.y)<=350&&std::abs(partner.player.position.z-player.position.z)<=350)available=true;}
            if(available){suppress(requests&~Pickup);return controls;}
            // An unavailable pickup must not consume a simultaneous valid action.
            suppress(Pickup);
        }
        if((controls.pressed&Anchor)&&player.grounded)suppress(requests&~Anchor);
        else if((controls.pressed&Grenade)&&grenades>0&&grenadeCooldown<=0&&player.grounded)suppress(requests&~Grenade);
    }
    return controls;
}
void Campaign::tickPlayer(const CollisionWorld& world,const CampaignInput& input){
    applyTesting();
    // Source ListRideableVitals/ChangeRideVitalState runs BEFORE either
    // request dispatcher. A transfer must not fire the old actor's weapon,
    // board after a ground pickup, or run a second transfer at tick end.
    if((ticks-1)%3==0)if(int candidate=nearbyVehicle();candidate>=0)vehicles[candidate].entered=false;
    bool entered=false,autoExited=false,startedMounted=mountedVehicle>=0;
    if((ticks-1)%3==0&&mountedVehicle>=0&&lifeSubTicks==0){
        const auto& suit=vehicles.at(mountedVehicle);
        bool hurt=hitReactionTicks>0&&(hitReactionAction==1020||hitReactionAction==1030);
        if(!hurt&&(suit.health<=0||suit.heat<=0)){exitVehicle();autoExited=true;}
    }
    bool rescue=false;
    if((input.pressed&Pickup)&&!autoExited&&!pickupTicks){
        if(coop&&!duel.enabled&&mountedVehicle<0){const auto& partner=actor(1-activeActor_);rescue=partner.health<=0&&
            std::abs(partner.player.position.x-player.position.x)<=350&&std::abs(partner.player.position.y-player.position.y)<=350&&std::abs(partner.player.position.z-player.position.z)<=350;}
        if(mountedVehicle>=0)mountOrExit();
        else if(!rescue&&nearbyVehicle()>=0)entered=mountOrExit();
    }
    auto controls=input;previousAimPitch=aimPitch;previousCameraYawOffset=cameraYawOffset;
    if(entered)controls.pressed&=~Pickup;
    bool recovering=recoverTicks>0||reviveTicks>0||hitReactionTicks>0;
    if(hitReactionTicks>0)--hitReactionTicks;
    if(recoverTicks>0)--recoverTicks;if(reviveTicks>0)--reviveTicks;
    if(recovering)controls={};
    grenadeCooldown=std::max(0.0,grenadeCooldown-tickSeconds);
    controls=prioritizeActions(controls);
    // Use the same eligibility for priority, charge cancellation and execution;
    // landing/cooldown changes later in this update cannot admit a second action.
    bool grenadeRequest=(controls.pressed&Grenade)&&mountedVehicle<0&&(player.grounded||(duel.enabled&&duel.training&&activeActor_==1))&&postAction<0&&!reloadTicks&&!pickupTicks&&!anchorTicks&&!grenadeTicks&&grenades>0&&grenadeCooldown<=0;
    bool cpuThrow=duel.enabled&&duel.training&&activeActor_==1;
    // DCpuRivalThrowGrenade is stationary for its entire committed action.
    if(cpuThrow&&(grenadeRequest||grenadeTicks))controls={};
    // Accepted higher-priority actions must not turn a held energy charge into
    // an unintended release shot while changing weapons, anchoring or throwing.
    if((controls.pressed&Pickup)||grenadeRequest)chargeTicks=0;
    controls=updatePlayerView(controls);
    if(mountedVehicle<0&&!anchorTicks&&postAction<0&&reloadTicks==0&&grenadeTicks==0&&
        (((controls.held|controls.pressed)&Attack)||(!rescue&&(controls.pressed&Pickup)))){
        // Original Versus does not reserve a post during the kneel. Both
        // humans may begin before either commits; fixed P1/P2 simulation
        // order resolves tied commitments. Campaign retains one shared action.
        int candidate=nearbyPost();if(candidate>=0){postAction=candidate;postActionTicks=0;postActionReturn=duel.enabled&&posts[candidate].raiseTicks==72;if(!duel.enabled)posts[candidate].activator=activeActor_;
            const auto& point=mission.objects[candidate].position;double range=distance(player.position,point);
            Vec3 offset=range>1?Vec3{(player.position.x-point.x)*70/range,0,(player.position.z-point.z)*70/range}:Vec3{-std::sin(player.yaw)*70,0,std::cos(player.yaw)*70};
            postStart=player.position;postDestination={point.x+offset.x,point.y,point.z+offset.z};
            postStartYaw=player.yaw;postTurn=angle(yawTo(postDestination,point)-postStartYaw);
        }
    }
    bool anchorRequest=(controls.pressed&Anchor)&&player.grounded&&mountedVehicle<0&&postAction<0&&!anchorTicks&&!grenadeTicks&&!reloadTicks&&!pickupTicks;
    bool blockedAnchor=anchorRequest&&!mission.canAnchor();
    if(anchorRequest&&!blockedAnchor)beginAnchor(world);
    // Even when anchorFlag is disabled the original breaks before movement,
    // grenade and weapon requests. Do not turn a retained charge into a release.
    if(blockedAnchor)controls.forward=controls.right=controls.turn=controls.pitch=0;
    bool interacting=postAction>=0;
    if(anchorTicks)controls={};
    // MoveMan3 commits the kneel before walking. A holstered swap still has
    // a locomotion track; only the ground pickup stops voluntary movement.
    bool startedPickup=false;
    if((controls.pressed&Pickup)&&!interacting&&grenadeTicks==0&&pickupTicks==0&&mountedVehicle<0){
        if(startedMounted||!revivePartner(world))startedPickup=pickupOrSwap(false);
    }
    if(pickupTicks>0&&pickupState!=20){
        controls.forward=controls.right=controls.turn=0;
        controls.pressed&=~QuickTurn;
        player.quickTurnState={};
    }
    if(interacting){controls={};++postActionTicks;
        // Source MoveMan3 raises on frame 11 and exits the stand on frame 22.
        // The native approach is presentation inside that clock, not extra time.
        if(postActionTicks==34){auto& post=posts[postAction];
            post.activator=activeActor_;
            if(postActionReturn){
                if(!duel.training)penalizeDuelDisplay(1-activeActor_);
                if(!post.returning){post.returnAscending=false;post.returnStart=post.raiseTicks;post.returnTicks=0;}
                post.returning=true;post.active=false;post.returnOwner=activeActor_;
            }else{post.rising=true;post.owner=activeActor_;}}
        if(postActionTicks>=67){
            // MoveMan3 state 82 scores when standing finishes, before the
            // independent post animation completes and increments UpCnt.
            if(duel.enabled)awardDuel(activeActor_,200+(posts[postAction].captures+1)*50,false);
            postAction=-1;postActionTicks=0;postActionReturn=false;}}
    bool wasWalking=walking;
    walking=std::hypot(controls.forward,controls.right)>.05;firing=false;double previousWalk=walkFrames;
    movingBackwards=walking&&controls.forward<0;
    bool vehicleTick=mountedVehicle>=0,anchorTick=anchorTicks>0;
    bool cpuMotion=duel.enabled&&duel.training&&activeActor_==1&&duel.cpu.motionActive&&!hitReactionTicks&&!(pickupTicks>0&&pickupState!=20);
    if(cpuMotion)driveCpuRivalMotion();else if(vehicleTick)driveVehicle(world,controls);else if(anchorTicks)driveAnchor(world);else{
        player.tick(world,controls.forward,controls.right,controls.turn,(controls.pressed&QuickTurn)!=0,false);
        drivePlayerHeight(world);
        // An Anchor launch can still be rising after the jump pose ends.
        if(player.position.y>player.previous.y&&player.velocityY>=0)
            if(auto stop=sweepAnchorBody(world,player.previous,player.position)){
                player.position=*stop;gravityUpper=0;player.velocityY=0;player.grounded=false;
                vehicleVerticalTicks=0;vehicleVerticalStep=0;vehicleVerticalTarget=stop->y;vehicleVerticalGrounded=false;
            }
    }
    // DriveReqForManByUser resets playerMoveFrames on movement start/stop;
    // MoveMan3 increments it even while idle. Do not use mission wall time
    // for idle poses or resume a stale walking loop after stopping.
    advancePlayerWalkClock(wasWalking);
    // Normal on-foot and suit states share the same recovered height step.
    // Anchor states own its accumulator during traversal-specific updates.
    if(anchorTick)gravityUpper=static_cast<int>(player.velocityY/10);
    if(player.position.y < -32767){health=0;pendingSwap=-1;pickupTicks=0;}
    if(ticks%3==0){playerHistory.push_front(player.position);if(playerHistory.size()>10)playerHistory.pop_back();}
    if(interacting&&postAction>=0&&postActionTicks<=9){
        double t=postActionTicks/9.0;t=t*t*(3-2*t);
        auto destination=interpolate(postStart,postDestination,t);
        player.position=world.move(player.position,{destination.x-player.position.x,0,destination.z-player.position.z},35,160,false,CollisionWorld::playerBodyLayers,false);
        player.yaw=postStartYaw+postTurn*t;
    }
    if(mission.snow&&walking&&player.grounded&&!vehicleTick)for(int frame=static_cast<int>(previousWalk+1e-8)+1;frame<=static_cast<int>(walkFrames+1e-8);frame++)
        if(frame%16==5||frame%16==13){auto foot=player.position;foot.y+=mission.footOffset;effects.spawn(EffectKind::SnowStep,foot,player.yaw);}
    if(exploration)return;
    wallHit=cpuMotion&&duel.cpu.motionBoundary;
    if(!cpuMotion&&sourceOutsideBoundary(player.attempted,mission)){
        // Test intent, not only the collision-resolved position: the warning
        // must still fire when terrain or a visible wall stops the same step.
        wallHit=true;player.position=player.previous;}
    if(vehicleTick&&mountedVehicle>=0)vehicles.at(mountedVehicle).position=player.position;
    attackCooldown=std::max(0.0,attackCooldown-tickSeconds);if(hurtTicks>0)--hurtTicks;
    if(pickupTicks>0&&!startedPickup){--pickupTicks;
        // MoveMan3 state 20 commits at source frame 2, not at the initial
        // request. Keep the remaining three source frames of action lock.
        if(pickupTicks==9&&pendingSwap>=0){int previous=activeSlot,selected=pendingSwap;pendingSwap=-1;equip(selected);
            if(activeSlot!=previous&&inventory[previous].type>=0&&inventory[previous].type<2&&inventory[previous].rounds<=0)inventory[previous]={};}
    }
    int clip=weaponType>=0?weaponDefinition(weaponType).clip:0;
    if(reloadTicks>0){--reloadTicks;if(reloadTicks==footReloadTicks-footReloadRefillTick){magazine=std::min(clip,rounds);cues.push_back({Cue::Reload,0,activeActor_});}}
    if(!recovering&&!vehicleTick&&!interacting&&!(controls.pressed&Pickup)&&grenadeTicks==0&&pickupTicks==0&&reloadTicks==0&&weaponType>=0&&weaponType<2&&rounds>0&&(magazine==0||((controls.pressed&Reload)&&magazine<clip)))reloadTicks=footReloadTicks;
    acquireTarget(world);
    if(!blockedAnchor&&!vehicleTick&&grenadeTicks==0&&!interacting&&pickupTicks==0){
        bool attack=((controls.held|controls.pressed)&Attack)!=0;
        if(weaponType==2){if(attack&&heat>=20000){int before=chargeTicks;chargeTicks=std::min(energyChargeLimitTicks,chargeTicks+1);
                energyChargePhase=before?(energyChargePhase+1)%energyChargeCycleTicks:0;
                if((before<energyChargeLimitTicks?chargeTicks%3==0:ticks%3==0)&&chargeTicks>12)
                    cues.push_back({Cue::SourceEffect,chargeTicks==45?24:20,activeActor_});}
            else if(chargeTicks){shoot(world,chargeTicks);chargeTicks=0;}firing=attack;}
        else if(attack){shoot(world);firing=reloadTicks==0&&weaponType>=0&&(weaponType>=2||rounds>0);}
    }
    if(grenadeRequest){
        grenadeTicks=grenadeActionTicks(cpuThrow);grenadeCooldown=grenadeTicks*tickSeconds;
    }
    if(grenadeTicks>0){
        // Reserve the action, not ammunition. The original decrements the
        // grenade weapon only when AddGrenade actually runs; an interrupted
        // windup must not consume a grenade or create a delayed projectile.
        if(grenadeTicks==grenadeReleaseTicks(cpuThrow)&&health>0){--grenades;if(cpuThrow){++duel.cpu.releases;awardDuel(1,20,false);}auto from=grenadeHandPosition(player.position,player.yaw,cpuThrow);
            Projectile grenade{from,from,{},2.1,2300,++shotSequence,true,4,0,activeActor_};
            grenade.flight.yaw=grenadeLaunchYaw(player.yaw+cameraYawOffset);projectiles.push_back(grenade);}
        --grenadeTicks;
    }
    if(!usesCpuRivalPose()&&mountedVehicle<0&&!anchorTicks&&!hitReactionTicks&&!recoverTicks&&!reviveTicks&&postAction<0&&!reloadTicks&&!pickupTicks&&!grenadeTicks&&(ticks-1)%3==0){
        constexpr double degrees=180/3.141592653589793;
        float body=sourceGameWrap(static_cast<float>(std::remainder(player.yaw*degrees,360.))),aim=sourceGameWrap(static_cast<float>(std::remainder((player.yaw+cameraYawOffset)*degrees,360.)));
        auto pose=sourcePlayerPose(playerRelativePitch,playerRelativeYaw,0,body,static_cast<float>(-aimPitch*degrees),aim,0,walking,firing,movingBackwards,player.grounded);
        playerRelativePitch=pose.pitch;playerRelativeYaw=pose.yaw;playerPoseDirection=pose.direction;
    }
}
CampaignInput Campaign::updatePlayerView(CampaignInput controls){
    if(controls.pressed&ChangeMode)firstPerson=!firstPerson;
    manualAim=(controls.held&MoveCamera)!=0;
    if((controls.pressed&ToggleAim)&&!manualAim)autoAim.cyclePending=true;
    if(controls.held&MoveCamera){cameraYawOffset=angle(cameraYawOffset-controls.right*1.8*tickSeconds);
        double pitch=controls.forward;controls.forward=controls.right=0;controls.pitch+=pitch;}
    else if(!(controls.held&Attack))cameraYawOffset*=std::pow(.55,tickSeconds*10);
    aimPitch=std::clamp(aimPitch+(controls.pitch+((controls.held&AimUp)?1:0)-((controls.held&AimDown)?1:0))*1.2*tickSeconds,-1.0,1.0);
    return controls;
}
void Campaign::advancePlayerWalkClock(bool wasWalking){
    if(walking!=wasWalking)walkFrames=0;
    walkFrames+=10*tickSeconds;
}
int Campaign::nearbyPost()const{
    for(size_t i=0;i<mission.objects.size();i++){
        const auto& object=mission.objects[i];if(object.type!=1||!object.enabled||(!duel.enabled&&posts[i].active)||(duel.enabled&&posts[i].owner==activeActor_&&posts[i].active)||posts[i].rising||posts[i].returning||(!duel.enabled&&posts[i].activator>=0&&posts[i].activator!=activeActor_))continue;
        if(std::abs(player.position.x-object.position.x)>200||std::abs(player.position.z-object.position.z)>200||std::abs(player.position.y-object.position.y)>180)continue;
        // ListActionDataPost stops on the first in-range eligible post, even
        // when its associated guardian blocks it. Only action 1212 releases
        // the post; recovery (1211) and disabled-but-associated slots block it.
        if(duel.enabled&&std::any_of(enemies.begin(),enemies.end(),[&](const auto& e){return e.definition.type==23&&e.definition.number==static_cast<int>(i)&&e.action!=1212;}))return -1;
        return static_cast<int>(i);
    }return -1;
}
int Campaign::activePosts()const{return static_cast<int>(std::count_if(posts.begin(),posts.end(),[](const auto& post){return post.active;}));}
std::pair<int,double> EnemyState::animation(double alpha)const{
    double time=stateTime+alpha*tickSeconds;
    if(definition.type==12)return {0,0};
    if(definition.type==23){double frame=cyclops.frame+cyclops.substep/3.+alpha/3.;return {0,action==1202?std::min(3.,frame):action==1203?std::max(0.,2-frame):guardState==2?2.:0.};}
    if(definition.type==13)return {0,std::fmod((age+alpha*tickSeconds)*10,27.0)};
    if(definition.type==14){double fraction=((worm.motion.substep+2)%3+alpha)/3.;const auto& pose=worm.visual;
        if(pose.previousPose==pose.motion.pose){int cycle=pose.motion.pose==0?17:action==501?11:0;
            if(cycle&&pose.previousPoseFrame==cycle-1&&pose.motion.poseFrame==0)return {pose.motion.pose,std::fmod(pose.previousPoseFrame+fraction,static_cast<double>(cycle))};
            return {pose.motion.pose,pose.previousPoseFrame+(pose.motion.poseFrame-pose.previousPoseFrame)*fraction};}
        return {pose.motion.pose,static_cast<double>(pose.motion.poseFrame)};}
    if(definition.type==15){if(dead)return {11,soldierDeathSample(stateTime,alpha).frame};
        bool moving=action==712||action==713||action==714||action==719||action==720||action==721||action==722||action==723||action==724||action>=725;
        return {nevec.pose,moving?std::fmod(soldierWalkFrames+alpha/3,15.):static_cast<double>(nevec.poseFrame)};}
    if(definition.type==20){const auto& pose=queen.visual;double fraction=((pose.motion.substep+2)%3+alpha)/3.;
        if(pose.previousPose==pose.motion.pose){if(pose.motion.pose==0&&pose.previousPoseFrame==74&&pose.motion.poseFrame==0)return {0,std::fmod(74+fraction,75.)};
            return {pose.motion.pose,pose.previousPoseFrame+(pose.motion.poseFrame-pose.previousPoseFrame)*fraction};}
        return {pose.motion.pose,static_cast<double>(pose.motion.poseFrame)};}
    if(definition.type==22){if(dead)return {21,std::clamp((time-tickSeconds)*10,0.,12.)};
        if(action==908||action==909){double fraction=((suit.motion.substep+2)%3+alpha)/3.;
            return {suit.motion.pose,suit.previousPose==suit.motion.pose?suit.previousPoseFrame+(suit.motion.poseFrame-suit.previousPoseFrame)*fraction:static_cast<double>(suit.motion.poseFrame)};}
        return {suit.motion.pose,suit.motion.poseFrame+(suit.motion.pose?((suit.motion.substep+2)%3+alpha)/3.:0)};}
    if(definition.type==31){if(dead)return {9,std::clamp((time-tickSeconds)*10,0.,12.)};
        return {suit.motion.pose,suit.motion.poseFrame+(suit.motion.pose?((suit.motion.substep+2)%3+alpha)/3.:0)};}
    if(definition.type==11){if(dead)return {2,std::min(55.0,time*10)};
        double fraction=((mantis.motion.substep+2)%3+alpha)/3.;
        return {mantis.motion.pose,mantis.previousPose==mantis.motion.pose?mantis.previousPoseFrame+(mantis.motion.poseFrame-mantis.previousPoseFrame)*fraction:static_cast<double>(mantis.motion.poseFrame)};}
    const auto& visual=spider.visual;double fraction=((visual.motion.substep+2)%3+alpha)/3.;
    return {visual.motion.pose,visual.previousPose==visual.motion.pose?visual.previousPoseFrame+(visual.motion.poseFrame-visual.previousPoseFrame)*fraction:static_cast<double>(visual.motion.poseFrame)};
}
bool Campaign::usesCpuRivalPose()const{
    return duel.enabled&&duel.training&&activeActor_==1&&duel.cpu.motionActive&&duel.cpu.poseActive&&health>0&&!hitReactionTicks&&!recoverTicks&&!reviveTicks&&!anchorTicks&&postAction<0&&!reloadTicks&&!pickupTicks;
}
double Campaign::playerUpperYawOffset()const{
    if(usesCpuRivalPose())return cpuRivalUpperOffset(duel.cpu.pose.action)*3.141592653589793/180;
    bool anchorShot=anchorTicks&&(anchorPhase==AnchorPhase::Windup||anchorPhase==AnchorPhase::Extending||anchorPhase==AnchorPhase::Retracting||anchorPhase==AnchorPhase::Recovering);
    if(anchorShot)return anchorUpperOffset(anchorAim.action)*3.141592653589793/180;
    bool normal=health>0&&player.grounded&&mountedVehicle<0&&!anchorTicks&&!hitReactionTicks&&!recoverTicks&&!reviveTicks&&postAction<0&&!reloadTicks&&!pickupTicks&&!grenadeTicks;
    return normal?playerPoseDirection*3.141592653589793/2:0;
}
PlayerAnimation Campaign::playerAnimation(double alpha,bool supportedStride)const{
    if(duel.enabled&&duel.respawnTicks[activeActor_]>0){
        double elapsed=114-duel.respawnTicks[activeActor_]+alpha;
        AnimationSample pose=elapsed<54?AnimationSample{34,std::max(0.,elapsed/3.),false}:AnimationSample{32,std::max(0.,(elapsed-57)/3.-10),false};return {pose,pose};}
    if(health<=0){AnimationSample dead{34,hitReactionAction==34&&hitReactionTicks>0?std::min(18.,(57-hitReactionTicks+alpha)/3.):18,false};return {dead,dead};}
    if(hitReactionTicks){AnimationSample hurt{hitReactionAction,((hitReactionAction>=26?75:18)-hitReactionTicks+alpha)/3.,false};
        // Original states 32/42 use falling, grounded and get-up actions.
        if(hitReactionAction==28){double frame=(75-hitReactionTicks+alpha)/3.;hurt=frame<6?AnimationSample{28,frame,false}:frame<16?AnimationSample{31,frame-6,false}:AnimationSample{33,frame-16,false};}
        if(hitReactionAction==29){double frame=(75-hitReactionTicks+alpha)/3.;hurt=frame<7?AnimationSample{29,frame,false}:frame<15?AnimationSample{30,frame-7,false}:AnimationSample{32,frame-15,false};}
        return {hurt,hurt};}
    if(recoverTicks){AnimationSample sample{32,(60-recoverTicks+alpha)/3.0,false};return {sample,sample};}
    if(reviveTicks){int elapsed=66-reviveTicks;AnimationSample sample{elapsed<33?41:43,((elapsed<33?elapsed:elapsed-33)+alpha)/3.0,false};return {sample,sample};}
    if(anchorTicks){bool shot=anchorPhase==AnchorPhase::Windup||anchorPhase==AnchorPhase::Extending||anchorPhase==AnchorPhase::Retracting||anchorPhase==AnchorPhase::Recovering;
        AnimationSample action{shot?anchorAim.action:40,shot?std::max(0.,(anchorTicks-2+alpha)/3.0):anchorPhase==AnchorPhase::Pulling?0:1+(anchorPhaseTicks+alpha)/3.0,false};return {action,action};}
    if(postAction>=0){
        if(postActionTicks<=9){AnimationSample sample{12,std::max(0.,(postActionTicks-1+alpha)/3.0)};return {sample,sample};}
        // Fit the complete kneel into the remaining source activation window;
        // keep the user's smooth approach without delaying the gameplay marker.
        AnimationSample sample{postActionTicks<34?41:43,postActionTicks<34?(postActionTicks-10+alpha)*11./24.:(postActionTicks-34+alpha)/3.,false};return {sample,sample};}
    if(usesCpuRivalPose()){
        const auto& now=duel.cpu.pose;const auto& previous=duel.cpu.previousPose;double frame=now.frame;
        if(now.action==previous.action){int cycle=now.action<5?24:now.action<10?2:now.action<20?16:0;
            int delta=now.frame-previous.frame;if(cycle&&delta<0)delta+=cycle;
            frame=previous.frame+delta*(((duel.cpu.clock-1)%3+alpha)/3.);}
        AnimationSample sample{now.action,frame,now.action<20};return {sample,sample};
    }
    double frame=walkFrames+alpha*tickSeconds*10;
    // Reverse the same 16-frame gait even when an upper-body action is playing.
    if(walking&&movingBackwards){frame=std::fmod(15-frame,16.);if(frame<0)frame+=16;}
    // The original player skeleton splits above bone 2 (pelvis is bone 1).
    // Locomotion owns the common root, keeping both meshes joined at the waist.
    // Play the 10 Hz clip once and unlock at its last frame on PC. The
    // source's frame-3 magazine refill and sound stay in sync with the clip.
    if(reloadTicks>0)return {{walking?12:2,frame},{21,std::clamp((footReloadTicks-reloadTicks+alpha)/3.,0.,6.),false}};
    if(pickupTicks>0){
        AnimationSample sample{pickupState==20?23:44,1+(15-pickupTicks+alpha)/3.0,false};
        // Only the holstered-weapon swap is an upper-body action. Ground
        // pickup's authored crouch lives in the pelvis and legs of clip 44.
        return {pickupState==20?AnimationSample{walking?12:2,frame}:sample,sample};
    }
    if(grenadeTicks>0){bool cpu=duel.enabled&&duel.training&&activeActor_==1;AnimationSample throwing{22,(cpu?0:1)+(grenadeActionTicks(cpu)-grenadeTicks+alpha)/3.0,false};
        return {walking?AnimationSample{12,frame}:throwing,throwing};}
    if(!player.grounded&&!supportedStride){AnimationSample sample{20,0,false};return {sample,sample};}
    AnimationSample sample{2+playerPoseDirection+(walking?10:0)+(firing?5:0),frame};return {sample,sample};
}
CampaignInput Campaign::testPilot()const{
    CampaignInput input;
    if(phase!=CampaignPhase::Playing){input.pressed=Confirm;return input;}
    int nearest=-1;double best=1e30;
    for(size_t i=0;i<enemies.size();i++)if(enemies[i].definition.enabled&&enemies[i].definition.type!=13&&!enemies[i].dead&&!enemies[i].removed){double d=distance(player.position,enemies[i].position);if(d<best){nearest=static_cast<int>(i);best=d;}}
    if(nearest<0)return input;
    double error=angle(yawTo(player.position,enemies[nearest].position)-player.yaw);
    input.turn=std::clamp(-error/(1.8*tickSeconds),-1.0,1.0);
    if(best>2200&&std::abs(error)<.1)input.forward=1;
    if(std::abs(error)<.15)input.held=Attack;
    return input;
}
void saveCampaignResult(const std::filesystem::path& path,const Campaign& game){
    if(!game.missionCompleted)return;
    auto state=std::filesystem::exists(path)?readJson(path):Json::object();
    if(state.value("schemaVersion",1)!=1)throw std::runtime_error("Unsupported native campaign save version; original preserved");
    state["schemaVersion"]=1;auto& result=state["missions"][game.missionKey];
    result["completed"]=true;result["completions"]=result.value("completions",0)+1;
    result["bestSeconds"]=std::min(result.value("bestSeconds",game.seconds),game.seconds);
    auto ranking=missionResult(game);
    result["bestScore"]=std::max(result.value("bestScore",0),ranking.score);
    result["bestRank"]=std::max(result.value("bestRank",0),ranking.rank);
    result["lastResult"]={{"seconds",game.seconds},{"kills",game.kills},{"enemyScore",game.score},{"health",game.health},
        {"teng",game.heat/1000},{"shots",game.shots},{"hits",game.hits},{"dataPosts",game.activePosts()},
        {"score",ranking.score},{"rank",ranking.rank},{"damageTaken",game.damageTaken},{"prototype",true}};
    result["lastResult"]["mode"]=game.coop?"coop":"single-player";result["lastResult"]["assisted"]=game.assisted;
    if(game.coop){result["lastResult"]["damageTaken"]=static_cast<long long>(game.damageTaken)+game.actor(1).damageTaken;
        auto& players=result["lastResult"]["players"];players=Json::array();for(int id=0;id<game.actorCount();id++){
        const auto& actor=game.actor(id);players.push_back({{"health",actor.health},{"teng",actor.heat/1000},{"shots",actor.shots},{"hits",actor.hits},{"kills",actor.personalKills},{"damageTaken",actor.damageTaken}});}}
    auto dash=game.missionKey.find('-');
    if(dash!=std::string::npos){int current=missionOrdinal({std::stoi(game.missionKey.substr(0,dash)),std::stoi(game.missionKey.substr(dash+1))});
        if(current<36)state["missions"][missionId(current+1).key()]["unlocked"]=true;}
    writeJson(path,state);
}
}
