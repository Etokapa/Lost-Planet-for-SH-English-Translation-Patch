#include "campaign.hpp"
#include "anchor_physics.hpp"
#include "player_shot.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
std::pair<int,double> vehicleAnimation(const VehicleState& vehicle,const PlayerState* rider,double alpha,bool supportedStride){
    if(!rider)return vehicle.health>0&&vehicle.heat>0?std::pair<int,double>{0,0}:std::pair<int,double>{vehicle.definition.type==0?9:21,12};
    int action=0;double phase=rider->walkFrames+alpha/3,frame=0;
    if(!rider->player.grounded&&!supportedStride)action=vehicle.definition.type==0?10:0;
    else {
        float relative=static_cast<float>(std::remainder(-rider->cameraYawOffset*180/3.141592653589793,360.));
        if(relative>=180)relative-=360;
        // Preserve the original branch order, including its unreachable final
        // positive >135-degree branch after >45 (rather than "fixing" it).
        if(rider->walking)action=relative<-135?2:relative<-45?4:relative>45?3:1;
        frame=rider->walking?(rider->vehicleReverse?std::fmod(31-std::fmod(phase,16.),16.):std::fmod(phase,16.)):std::fmod(phase,2.);
    }
    int side=rider->vehicleShotSide;
    if(rider->vehicleFireTicks>0||rider->firing){action=vehicle.definition.type==0?5+side:17+side;frame=std::clamp((32-rider->vehicleFireTicks+alpha)/3.,0.,10.);}
    if(rider->hitReactionTicks>0&&rider->hitReactionAction>=1020){
        int state=rider->hitReactionAction,frames=state==1040?39:state==1030?51:42;
        action=(vehicle.definition.type==0?7:19)+(state==1030?1:state==1040?2:0);
        frame=(frames-rider->hitReactionTicks+alpha)/3.;}
    return {action,frame};
}
int Campaign::nearbyVehicle(bool initializing)const{
    if(mountedVehicle>=0||(!initializing&&!player.grounded)||anchorTicks)return -1;
    for(size_t i=0;i<vehicles.size();i++){const auto& vehicle=vehicles[i];
        if(vehicle.owner<0&&vehicle.enabled&&vehicle.health>0&&vehicle.heat>0&&std::hypot(player.position.x-vehicle.position.x,player.position.z-vehicle.position.z)<300)return static_cast<int>(i);}
    return -1;
}
bool Campaign::initializeMissionVehicle(){
    if(ticks!=0||activeActor()!=0)return false;
    int candidate=nearbyVehicle(true);if(candidate<0)return false;
    // DriveOnMain's initialization loop uses exact X/Z equality. It boards
    // the first rideable candidate if ANY authored slot coincides, rather
    // than assuming that the coincident slot itself is the candidate.
    bool coincident=std::any_of(vehicles.begin(),vehicles.end(),[&](const auto& vehicle){return vehicle.position.x==player.position.x&&vehicle.position.z==player.position.z;});
    if(!coincident)return false;
    auto& vehicle=vehicles[candidate];mountedVehicle=candidate;vehicle.owner=0;vehicle.entered=true;vehicleVerticalTicks=0;
    // Initialization retains the authored player bearing, unlike a manual
    // mount, which adopts the parked suit's bearing.
    vehicle.yaw=vehicle.previousYaw=player.yaw;
    return true;
}
void Campaign::exitVehicle(){
    auto& vehicle=vehicles.at(mountedVehicle);vehicle.owner=-1;vehicle.previous=vehicle.position=player.position;vehicle.yaw=vehicle.previousYaw=player.yaw+cameraYawOffset;
    mountedVehicle=-1;pickupTicks=0;hurtTicks=hitReactionTicks=vehicleFireTicks=0;hitReactionAction=24;walking=firing=false;
}
bool Campaign::mountOrExit(){
    if(health<=0)return false;
    if(mountedVehicle>=0){
        if(lifeSubTicks>0||(hitReactionTicks>0&&(hitReactionAction==1020||hitReactionAction==1030)))return false;
        exitVehicle();return true;}
    if(hitReactionTicks>0||recoverTicks>0||reviveTicks>0)return false;
    int index=nearbyVehicle();if(index<0)return false;
    auto& vehicle=vehicles[index];mountedVehicle=index;vehicle.entered=true;vehicle.owner=activeActor();vehicleVerticalTicks=0;
    // ChangeRideVitalState changes facing, not playerPos. The mounted model is
    // rendered at the pilot; its old parked position must not cause a camera
    // teleport or interpolate the suit across the boarding radius.
    player.yaw=vehicle.yaw;cameraYawOffset=previousCameraYawOffset=0;vehicle.previous=vehicle.position=player.position;
    reloadTicks=chargeTicks=pickupTicks=grenadeTicks=hurtTicks=vehicleFireTicks=0;pendingSwap=-1;
    if(postAction>=0&&posts.at(postAction).activator==activeActor_&&!posts.at(postAction).rising&&!posts.at(postAction).returning)posts.at(postAction).activator=-1;
    postAction=-1;postActionTicks=0;postActionReturn=false;return true;
}
void Campaign::drivePlayerHeight(const CollisionWorld& world){
    if(vehicleVerticalTicks==0){
        auto vertical=sourcePlayerVertical(player.position,gravityUpper,player.grounded,world,mission.footOffset);
        vehicleVerticalStep=(vertical.position.y-player.position.y)/3;vehicleVerticalTarget=vertical.position.y;
        vehicleVerticalGrounded=vertical.grounded;gravityUpper=vertical.upper;
    }
    player.position.y+=vehicleVerticalStep;
    if(vehicleVerticalStep<0)player.grounded=false;
    if(++vehicleVerticalTicks==3){player.position.y=vehicleVerticalTarget;player.grounded=vehicleVerticalGrounded;vehicleVerticalTicks=0;}
    player.velocityY=gravityUpper*10;
}
void Campaign::driveVehicle(const CollisionWorld& world,const CampaignInput& input){
    auto& vehicle=vehicles.at(mountedVehicle);vehicle.previous=vehicle.position;vehicle.previousYaw=vehicle.yaw;
    if(vehicle.health<=0){player.previous=player.position;player.previousYaw=player.yaw;
        // DriveOnMain's common height block still runs in state 1040. Keep
        // its in-flight phase while the death action locks horizontal input.
        player.attempted=player.position;drivePlayerHeight(world);vehicle.position=player.position;walking=firing=false;
        return;}
    auto controls=input;int requestedSide=-1;
    bool shooting=vehicleFireTicks>0;
    if(!shooting)for(int side=0;side<2;side++)if(((controls.held|controls.pressed)&(side?Grenade:Attack))&&vehicle.missiles[side]>0&&vehicle.cooldown[side]<=1e-9){requestedSide=side;break;}
    // DriveReqForVitalByUser selects state 1013/1014 for eleven source frames.
    // The shared firing action blocks movement/another arm, not its independent
    // ammunition. A held trigger may select the next shot when it completes.
    if(shooting||requestedSide>=0){controls={};walking=false;firing=true;}
    vehicleReverse=controls.forward<0;
    player.previous=player.position;player.previousYaw=player.yaw;
    player.turn(controls.turn,(controls.pressed&QuickTurn)!=0,true);
    double forward=controls.forward,right=controls.right,length=std::hypot(forward,right);if(length>1){forward/=length;right/=length;}
    // MoveVital3 uses the same 80/65 source displacements as walking.
    double speed=forward<0?650:800;Vec3 delta{(std::sin(player.yaw)*forward-std::cos(player.yaw)*right)*speed*tickSeconds,0,
        (-std::cos(player.yaw)*forward-std::sin(player.yaw)*right)*speed*tickSeconds};
    player.attempted={player.position.x+delta.x,player.position.y,player.position.z+delta.z};
    player.position=world.move(player.position,delta,100,400,true,CollisionWorld::playerBodyLayers,false);
    drivePlayerHeight(world);
    vehicle.position=player.position;vehicle.yaw=player.yaw;
    acquireTarget(world);
    if(requestedSide>=0){int side=requestedSide;
            double yaw=player.yaw+cameraYawOffset;const auto aim=aimSolution(world,player.position,yaw,aimPitch,true);
            auto destination=aim.point,start=aim.start;
            Vec3 direction{destination.x-start.x,destination.y-start.y,destination.z-start.z};
            double length=std::hypot(std::hypot(direction.x,direction.z),direction.y);if(length>0){direction.x/=length;direction.y/=length;direction.z/=length;}else direction={};
            const auto& arm=weaponDefinition(1);
            projectiles.push_back({start,start,{direction.x*arm.speed,direction.y*arm.speed,direction.z*arm.speed},arm.lifetime,arm.power,++shotSequence,false,1,0,activeActor()});
            effects.spawn(EffectKind::MissileMuzzle,playerSuitMuzzle(player.position,player.yaw,side),player.yaw);
            --vehicle.missiles[side];vehicle.cooldown[side]=.6;vehicleFireTicks=33;lastShotWeapon=1;vehicleShotSide=side;++shots;cues.push_back({Cue::Shot,1,activeActor_});
    }
    if(vehicleFireTicks>0)--vehicleFireTicks;
}
}
