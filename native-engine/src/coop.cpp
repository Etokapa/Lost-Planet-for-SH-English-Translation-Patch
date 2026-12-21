#include "campaign.hpp"
#include "source_collision.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace lp {
void Campaign::predictMovement(const CollisionWorld& world,const CampaignInput& input,int actorIndex){
    if(phase!=CampaignPhase::Playing)return;ActorScope scope(*this,actorIndex);
    if(health<=0||recoverTicks||reviveTicks||hitReactionTicks||postAction>=0||anchorTicks||mountedVehicle>=0)return;
    // Only the local kinematic pose is predicted. Damage, ammunition, scripts,
    // interactions, pickups and the authoritative world never run on a guest.
    previousAimPitch=aimPitch;previousCameraYawOffset=cameraYawOffset;
    auto controls=updatePlayerView(prioritizeActions(input));
    if((controls.pressed&Anchor)&&player.grounded&&!mission.canAnchor())controls.forward=controls.right=controls.turn=0;
    player.tick(world,controls.forward,controls.right,controls.turn,(controls.pressed&QuickTurn)!=0,false);
    drivePlayerHeight(world);
    bool wasWalking=walking;walking=std::hypot(controls.forward,controls.right)>.05;movingBackwards=walking&&controls.forward<0;
    advancePlayerWalkClock(wasWalking);
    if(!exploration){wallHit=sourceOutsideBoundary(player.attempted,mission);if(wallHit)player.position=player.previous;}
}
PlayerState& Campaign::actor(int index){if(index<0||index>=actorCount())throw std::out_of_range("Player index");return index==activeActor_?static_cast<PlayerState&>(*this):secondary_;}
const PlayerState& Campaign::actor(int index)const{if(index<0||index>=actorCount())throw std::out_of_range("Player index");return index==activeActor_?static_cast<const PlayerState&>(*this):secondary_;}
void Campaign::selectActor(int index){(void)actor(index);if(index!=activeActor_){std::swap(static_cast<PlayerState&>(*this),secondary_);activeActor_=index;}}
Campaign::ActorScope::ActorScope(Campaign& game,int index):game_(game),previous_(game.activeActor_){game_.selectActor(index);}
Campaign::ActorScope::~ActorScope(){game_.selectActor(previous_);}
void Campaign::enableCoop(const CollisionWorld& world){
    if(coop)return;if(activeActor_!=0)throw std::logic_error("Co-op initialization requires primary context");
    secondary_=static_cast<PlayerState&>(*this);coop=true;
    secondary_.mountedVehicle=-1;secondary_.vehicleFireTicks=0;if(mountedVehicle>=0)vehicles.at(mountedVehicle).owner=0;
    auto position=world.move(player.position,{std::cos(player.yaw)*120,0,std::sin(player.yaw)*120},35,160,true,CollisionWorld::playerBodyLayers,player.grounded);
    secondary_.player.position=secondary_.player.previous=secondary_.player.attempted=position;
    secondary_.vehicleVerticalTicks=0;secondary_.vehicleVerticalStep=0;secondary_.vehicleVerticalTarget=position.y;
    secondary_.playerHistory.assign(10,position);
    // A scripted mandatory single suit must not strand the second player.
    // Append a native-only instance, retaining every original MDT index.
    bool mandatory=vehicles.size()==1&&std::any_of(mission.triggers.begin(),mission.triggers.end(),[](const auto& trigger){return trigger.type==7&&trigger.parameters[0]!=1&&trigger.parameters[1]==0;});
    if(mandatory&&vehicles[0].enabled&&vehicles[0].health>0){auto duplicate=vehicles[0];duplicate.owner=-1;duplicate.entered=false;
        duplicate.position=world.move(duplicate.position,{220,0,0},100,400,true);duplicate.previous=duplicate.position;vehicles.push_back(duplicate);}
}
bool Campaign::coopAreaReady(const CollisionWorld& world,size_t triggerIndex,int objectIndex){
    auto& waited=areaWaitTicks.at(triggerIndex);const auto& object=mission.objects.at(objectIndex);int leader=-1;bool together=true;
    for(int id=0;id<actorCount();id++){const auto& owned=actor(id);bool inside=std::hypot(owned.player.position.x-object.position.x,owned.player.position.z-object.position.z)<areaTriggerRadius(missionKey,object);
        if(inside&&owned.health>0)leader=id;together&=inside;}
    if(leader<0){waited=0;return false;}if(together){waited=0;return true;}
    if(++waited<150)return false;
    const auto& source=actor(leader).player;auto& partner=actor(1-leader);
    Vec3 destination=world.move(source.position,{std::cos(source.yaw)*120,0,std::sin(source.yaw)*120},35,160,true);
    if(auto floor=world.ground(destination,source.position.y+150))destination.y=*floor-mission.footOffset;else destination=source.position;
    // This is synchronized area transfer, not a revive or an in-mission respawn.
    partner.player.position=partner.player.previous=partner.player.attempted=destination;partner.player.velocityY=0;partner.player.grounded=true;
    // An old airborne plan must not pull a transferred body back toward its
    // previous area's height on the next substep.
    partner.vehicleVerticalTicks=0;partner.vehicleVerticalStep=0;partner.vehicleVerticalTarget=destination.y;partner.vehicleVerticalGrounded=true;partner.gravityUpper=-100;
    partner.playerHistory.assign(10,destination);partner.anchorPhase=AnchorPhase::Idle;partner.anchorTicks=0;partner.anchorConnected=false;
    partner.postAction=-1;partner.postActionTicks=0;partner.walking=partner.firing=false;
    if(partner.mountedVehicle>=0){auto& vehicle=vehicles.at(partner.mountedVehicle);vehicle.position=vehicle.previous=destination;}
    waited=0;return true;
}
bool Campaign::allPlayersDown()const{for(int i=0;i<actorCount();i++)if(actor(i).health>0)return false;return true;}
int Campaign::nearestLivingActor(Vec3 position)const{
    int best=0;double distance=std::numeric_limits<double>::max();
    for(int i=0;i<actorCount();i++){const auto& p=actor(i);if(p.health<=0)continue;
        double length=std::hypot(p.player.position.x-position.x,p.player.position.z-position.z);
        if(length<distance){distance=length;best=i;}}return best;
}
bool Campaign::revivePartner(const CollisionWorld& world){
    if(!coop||duel.enabled||health<=0)return false;auto& partner=actor(1-activeActor_);if(partner.health>0)return false;
    auto from=player.position,to=partner.player.position;
    if(std::abs(from.x-to.x)>350||std::abs(from.y-to.y)>350||std::abs(from.z-to.z)>350)return false;
    from.y+=100;to.y+=100;if(world.raycast(from,to))return false;
    partner.health=maximumHealth;partner.heat=300000;partner.recoverTicks=60;partner.hurtTicks=60;partner.lastDamage=ticks;
    partner.autoRecover=false;
    partner.hitReactionTicks=partner.vehicleFireTicks=0;
    partner.postAction=-1;partner.postActionTicks=partner.grenadeTicks=partner.reloadTicks=partner.chargeTicks=partner.anchorTicks=0;
    partner.pickupTicks=0;partner.pendingSwap=-1;
    partner.anchorPhase=AnchorPhase::Idle;partner.anchorConnected=false;partner.walking=partner.firing=false;
    if(partner.mountedVehicle>=0){vehicles.at(partner.mountedVehicle).owner=-1;partner.mountedVehicle=-1;}
    if(auto floor=world.ground(partner.player.position,partner.player.position.y+150))partner.player.position.y=*floor;
    partner.player.previous=partner.player.position;partner.player.velocityY=0;partner.player.grounded=true;partner.player.quickTurnState={};
    partner.playerHistory.assign(10,partner.player.position);partner.target=-1;
    reviveTicks=66;cues.push_back({Cue::Pickup,0,activeActor_});return true;
}
}
