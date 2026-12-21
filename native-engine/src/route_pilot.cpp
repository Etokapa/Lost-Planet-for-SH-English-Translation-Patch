#include "route_pilot.hpp"
#include "player_shot.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
namespace {
double range(Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.z-b.z);}
bool victoryChain(const Campaign& game,int index){
    auto flags=game.eventFlags;bool success=false,failure=false;
    for(int depth=0;depth<64;depth++){
        if(index<0||index>=static_cast<int>(game.mission.events.size()))return false;
        const auto& event=game.mission.events[index];int next=event.next;
        if(event.type==2){if(event.parameters[0])success=true;else failure=true;}
        if(event.type==20||event.type==22){int flag=event.parameters[0];if(flag<1||flag>32)return false;auto bit=1u<<(flag-1);
            if(event.type==20){if(event.parameters[1])flags|=bit;else flags&=~bit;}
            else if(!(flags&bit))next=event.parameters[5];}
        if(next>0)index+=next;
        else if(next<0){auto found=std::find_if(game.mission.events.begin(),game.mission.events.end(),[&](const auto& candidate){return candidate.number==-next;});
            if(found==game.mission.events.end())return false;index=static_cast<int>(found-game.mission.events.begin());}
        else return success&&!failure;
    }return false;
}
}
std::optional<double> RoutePilot::grenadeAim(const Campaign& game,const CollisionWorld& world,int target){
    const auto& enemy=game.enemies[target];auto body=game.player.position;
    if(game.ticks-grenadePlanTick_<15&&grenadePlanTarget_==target&&range(body,grenadePlanFrom_)<150&&range(enemy.position,grenadePlanTo_)<200)return grenadeHeading_;
    grenadePlanTick_=game.ticks;grenadePlanTarget_=target;grenadePlanFrom_=body;grenadePlanTo_=enemy.position;grenadeHeading_.reset();
    double heading=std::atan2(enemy.position.x-body.x,-(enemy.position.z-body.z)),best=700;
    for(int offset:{0,-10,10,-20,20,-40,40,-60,60}){
        double yaw=heading+offset*3.141592653589793/180;GrenadeFlight flight;flight.yaw=grenadeLaunchYaw(yaw);
        auto point=grenadeHandPosition(body,yaw);
        for(int tick=0;tick<48;tick++)point=advanceGrenade(flight,point,world,game.missionKey.front()-'0').position;
        if(std::hypot(range(body,point),body.y-point.y)<950)continue; // Original self-blast, not the old damped bounce.
        double miss=std::hypot(range(enemy.position,point),enemy.position.y-point.y);
        if(miss<best){best=miss;grenadeHeading_=yaw;}
    }return grenadeHeading_;
}
CampaignInput RoutePilot::travel(const Campaign& game,Vec3 destination){
    anchorAiming_=false;
    destination_=destination;
    auto point=navigation_.waypoint(game.player.position,destination);CampaignInput input;
    if(range(game.player.position,point)<25){
        if(range(game.player.position,destination)<100)return input;
        // Failed walking plans are not a reason to freeze the pilot forever.
        // Try a real wall hook, then let ordinary movement/physics resolve it.
        double heading=std::atan2(destination.x-game.player.position.x,-(destination.z-game.player.position.z));
        double error=std::remainder(heading-game.player.yaw,6.283185307179586);input.turn=std::clamp(-error/(1.8*tickSeconds),-1.,1.);
        if(range(anchorFrom_,game.player.position)>250){anchorChoice_=0;anchorFrom_=game.player.position;}
        constexpr std::array pitches{.15,.35,.6,.8,0.,-.2,-.5};const size_t count=alternateHooks_?pitches.size():4;
        for(size_t choice=0;choice<count;choice++){auto index=(anchorChoice_+choice)%count;double pitch=pitches[index];if(game.player.grounded&&game.mountedVehicle<0&&navigation_.anchorWall(game.player.position,heading,pitch)){
            anchorAiming_=true;
            input.pitch=std::clamp((pitch-game.aimPitch)/(1.2*tickSeconds),-1.,1.);
            if(!game.player.quickTurnState.active&&std::abs(error)<.03&&std::abs(pitch-game.aimPitch)<.03&&
                navigation_.anchorWall(game.player.position,game.player.yaw+game.cameraYawOffset,game.aimPitch)){input.pressed=Anchor;if(alternateHooks_)anchorChoice_=static_cast<int>((index+1)%count);}
            return input;
        }}
        if(std::abs(error)<.35){input.forward=1;input.right=((game.ticks/90)&1)?-.6:.6;}return input;
    }
    double error=std::remainder(std::atan2(point.x-game.player.position.x,-(point.z-game.player.position.z))-game.player.yaw,6.283185307179586);
    input.turn=std::clamp(-error/(1.8*tickSeconds),-1.,1.);if(std::abs(error)<.35)input.forward=1;
    if(evadeClearance_>0&&world_&&game.mountedVehicle<0){
        // Test-only local steering for low-health escape routes. Evaluate
        // collision-checked walking directions; only normal axes are emitted.
        auto from=game.player.position;double heading=std::atan2(point.x-from.x,-(point.z-from.z)),best=1e30;std::optional<double> selected;
        double step=std::min(450.,range(from,point));
        for(double offset:{0.,-.35,.35,-.7,.7,-1.05,1.05,-1.57,1.57}){
            double angle=heading+offset;Vec3 to{from.x+std::sin(angle)*step,from.y,from.z-std::cos(angle)*step};
            auto floor=world_->ground(to,from.y+150);if(!floor)continue;to.y=*floor;if(!navigation_.walkLine(from,to))continue;
            double score=range(to,point),vx=to.x-from.x,vz=to.z-from.z,length=vx*vx+vz*vz;
            for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type!=13&&std::abs(enemy.position.y-from.y)<500&&range(enemy.position,from)<1800){
                double along=length>0?std::clamp(((enemy.position.x-from.x)*vx+(enemy.position.z-from.z)*vz)/length,0.,1.):0;
                double separation=std::hypot(enemy.position.x-from.x-along*vx,enemy.position.z-from.z-along*vz);
                score+=8*std::max(0.,evadeClearance_-separation);}
            if(score<best){best=score;selected=angle;}
        }
        if(selected){double yaw=game.player.yaw-input.turn*1.8*tickSeconds;input.forward=std::cos(*selected-yaw);input.right=-std::sin(*selected-yaw);return input;}
    }
    if(std::abs(error)>2.5)input.pressed=QuickTurn;
    if(input.forward&&range(previous_,game.player.position)<1){if(++stuckTicks_>60){navigation_.plan(game.player.position,destination);stuckTicks_=0;input.right=.8;}}
    else stuckTicks_=0;previous_=game.player.position;return input;
}
CampaignInput RoutePilot::next(const Campaign& game,const CollisionWorld& world){
    if(game.phase==CampaignPhase::Dialogue){if(acknowledgeTicks_){--acknowledgeTicks_;return {};}acknowledgeTicks_=9;return {0,0,0,0,Confirm};}
    if(game.phase!=CampaignPhase::Playing||game.health<=0)return {};
    if(spawnObject_>=0&&(spawnObject_>=static_cast<int>(game.enemies.size())||!game.enemies[spawnObject_].reservedSpawn))spawnObject_=-1;
    if(game.postAction>=0||game.reviveTicks||game.recoverTicks||game.anchorTicks||game.grenadeTicks)return {};
    if(game.coop&&!game.duel.enabled){const auto& partner=game.actor(1-game.activeActor());auto from=game.player.position,to=partner.player.position;
        if(partner.health<=0&&std::max({std::abs(from.x-to.x),std::abs(from.y-to.y),std::abs(from.z-to.z)})<300){
            from.y+=100;to.y+=100;if(!world.raycast(from,to))return {0,0,0,0,Pickup};}}
    auto requiredPost=[&](int index){for(size_t i=0;i<game.mission.triggers.size();i++){const auto& trigger=game.mission.triggers[i];
        if(game.triggerRemaining[i]!=0&&trigger.type==7&&trigger.parameters[0]==1&&trigger.parameters[1]==index)return true;}return false;};
    bool heatObjective=false;for(size_t i=0;i<game.mission.triggers.size();i++)if(game.triggerRemaining[i]!=0&&game.mission.triggers[i].type==3&&game.heat/1000<=game.mission.triggers[i].parameters[0])heatObjective=true;
    bool resourcePosts=objectiveFirst_&&heatObjective&&evadeClearance_>0;
    auto threatRange=[&](Vec3 point){double closest=1e30;
        for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type!=13&&std::abs(enemy.position.y-point.y)<600)
            closest=std::min(closest,range(point,enemy.position));return closest;};
    bool postSafe=!resourcePosts||evadeClearance_<=0||threatRange(game.player.position)>800;
    // Prioritize authored post objectives, not optional posts that can distract
    // the pilot from a boss. This still sends the ordinary Attack action.
    if(int post=game.nearbyPost();post>=0&&postSafe&&(!resourcePosts||evadeClearance_<=0||threatRange(game.mission.objects[post].position)>=std::max(800.,evadeClearance_))&&(optionalPosts_||requiredPost(post)||resourcePosts))return {0,0,0,Attack};
    // Some missions require traversal, not exterminating every visible actor.
    // Read the current flag branch; only ordinary area entry can execute it.
    // Evasive pilots still pursue escape objectives: fetching a weapon can
    // lead to an unrelated, unreachable roof rather than the authored exit.
    // Local steering and entry selection below avoid enemies using real input.
    if(!avoidVisible_&&(!(objectiveFirst_&&evadeClearance_>0)||escapeFirst_))for(size_t i=0;i<game.mission.triggers.size();i++){const auto& trigger=game.mission.triggers[i];
        if(!game.triggerRemaining[i]||trigger.type!=7||trigger.parameters[0]!=1)continue;int index=trigger.parameters[1];
        if(index>=0&&index<static_cast<int>(game.mission.objects.size())){const auto& object=game.mission.objects[index];
            if(object.enabled&&object.type==4&&victoryChain(game,trigger.area))return enterArea(game,world,index);}}
    bool ammunition=game.weaponType>=2?game.heat>=20000:game.weaponType>=0&&game.rounds>0;
    if(game.mountedVehicle>=0){const auto& vehicle=game.vehicles[game.mountedVehicle];ammunition=vehicle.missiles[0]>0||vehicle.missiles[1]>0;}
    bool enemiesRemain=std::any_of(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type!=13;});
    if(game.mountedVehicle>=0&&!ammunition){
        // Empty missile pods do not make a live Vital Suit useless: its normal
        // walking contact can crush the remaining ground spiders. Dismounting
        // here stranded the authored unarmed suit mission with one enemy left.
        int crush=-1;double closest=1e30;bool other=false;
        for(size_t i=0;i<game.enemies.size();i++){const auto& enemy=game.enemies[i];if(!enemy.definition.enabled||enemy.dead||enemy.removed||enemy.definition.type==13)continue;
            if(enemy.definition.type!=10){other=true;continue;}double distance=range(game.player.position,enemy.position);
            if(distance<closest){closest=distance;crush=static_cast<int>(i);}}
        if(crush>=0&&!other){auto input=travel(game,game.enemies[crush].position);if(closest<240)input.forward=1;return input;}
        return {0,0,0,0,Pickup};
    }
    const auto* suit=game.mountedVehicle>=0?&game.vehicles[game.mountedVehicle]:nullptr;
    bool timed=std::any_of(game.mission.triggers.begin(),game.mission.triggers.end(),[](const auto& trigger){return trigger.type==8;});
    bool quota=false;for(size_t i=0;i<game.mission.triggers.size();i++){const auto& trigger=game.mission.triggers[i];
        quota|=game.triggerRemaining[i]!=0&&trigger.type==4&&
            ((trigger.parameters[0]==2&&game.kills<trigger.parameters[2])||(enemiesRemain&&(trigger.parameters[0]==1||trigger.parameters[0]==5)));}
    int health=suit?suit->health:game.health,maximum=suit?4000:PlayerState::maximumHealth;
    bool urgent=health<maximum/3||(!suit&&game.weaponType>=2&&game.heat<20000);
    // A timed kill quota takes priority over topping up otherwise safe resources.
    // Emergency healing / energy ammunition still override combat as normal.
    bool needHeat=heatObjective||((!timed||!quota||urgent)&&((suit?suit->heat:game.heat)<100000||health<maximum));
    if(needHeat){int nearest=-1;double best=1e30;for(size_t i=0;i<game.heatDrops.size();i++){const auto& drop=game.heatDrops[i];if(drop.collected||drop.expired)continue;
            if(resourcePosts&&evadeClearance_>0&&threatRange(drop.position)<600)continue; // Clear the attacker before walking into its drop.
            double distance=range(game.player.position,drop.position);if(distance<best){best=distance;nearest=static_cast<int>(i);}}
        if(nearest>=0){if(heatObjective&&game.mountedVehicle>=0)return {0,0,0,0,Pickup};
            if(best<150&&std::abs(game.player.position.y-game.heatDrops[nearest].position.y)<200)return {};
            return travel(game,game.heatDrops[nearest].position);}}
    if(game.mountedVehicle<0){for(size_t i=0;i<game.vehicles.size();i++){const auto& vehicle=game.vehicles[i];
        if(!vehicle.enabled||vehicle.owner>=0||vehicle.health<=0||vehicle.heat<=0||(vehicle.missiles[0]==0&&vehicle.missiles[1]==0))continue;
        bool mandatory=false;for(size_t t=0;t<game.mission.triggers.size();t++){const auto& trigger=game.mission.triggers[t];if(game.triggerRemaining[t]!=0&&trigger.type==7&&trigger.parameters[0]!=1&&trigger.parameters[1]==static_cast<int>(i)&&!vehicle.entered)mandatory=true;}
        bool heavy=enemiesRemain&&std::any_of(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.definition.enabled&&!enemy.dead&&(enemy.definition.type==11||enemy.definition.type==20||enemy.definition.type==22||enemy.definition.type==31);});
        if(mandatory||(heavy&&range(game.player.position,vehicle.position)<2500)){if(range(game.player.position,vehicle.position)<250)return {0,0,0,0,Pickup};return travel(game,vehicle.position);}
    }}
    // Cautious verification pilots equip authored anti-suit ordnance before
    // spending the whole mission's heat budget strafing with the starter gun.
    // Only normal walk/pickup controls are emitted; no loadout/state edits.
    if(avoidVisible_&&enemiesRemain&&game.mountedVehicle<0&&game.weaponType==0&&
        std::any_of(game.enemies.begin(),game.enemies.end(),[](const auto& enemy){return enemy.definition.enabled&&!enemy.dead&&(enemy.definition.type==22||enemy.definition.type==31);})){ 
        const auto& other=game.inventory[game.activeSlot^1];if((other.type==1&&other.rounds>0)||(other.type==2&&game.heat>=20000))return {0,0,0,0,Pickup};
        int upgrade=-1;double best=1e30;for(size_t i=0;i<game.pickups.size();i++){const auto& item=game.pickups[i];if(!item.enabled||item.definition.rounds<=0)continue;
            bool energy=item.definition.type==2&&game.heat>=200000;if(!energy&&item.definition.type!=1)continue;
            double distance=range(game.player.position,item.definition.position),score=distance+(energy?0:6000);if(distance<6000&&score<best){best=score;upgrade=static_cast<int>(i);}}
        if(upgrade>=0){const auto& point=game.pickups[upgrade].definition.position;if(range(game.player.position,point)<250&&std::abs(game.player.position.y-point.y)<300)return {0,0,0,0,Pickup};return travel(game,point);}
    }
    if(!ammunition&&enemiesRemain&&game.mountedVehicle<0){const auto& other=game.inventory[game.activeSlot^1];if((other.type>=2&&game.heat>=20000)||(other.type>=0&&other.rounds>0))return {0,0,0,0,Pickup};
        int closest=-1;double best=1e30;for(size_t i=0;i<game.pickups.size();i++){const auto& item=game.pickups[i];if(!item.enabled||item.definition.type==4)continue;
            double length=range(game.player.position,item.definition.position);if(length<best){closest=static_cast<int>(i);best=length;}}
        if(closest>=0){if(best<250&&std::abs(game.player.position.y-game.pickups[closest].definition.position.y)<300)return {0,0,0,0,Pickup};return travel(game,game.pickups[closest].definition.position);}
    }
    if(postSafe&&(!urgent||optionalPosts_||resourcePosts)&&!(timed&&quota)){
        int post=-1;double best=1500;
        for(size_t i=0;i<game.posts.size();i++){const auto& object=game.mission.objects[i];
            if(object.type!=1||!object.enabled||game.posts[i].active||game.posts[i].rising||(!optionalPosts_&&!requiredPost(static_cast<int>(i))&&!resourcePosts))continue;
            if(resourcePosts&&evadeClearance_>0&&threatRange(object.position)<std::max(800.,evadeClearance_))continue;
            double distance=range(game.player.position,object.position);
            // A separate acceptance strategy pursues authored post/heat goals
            // beyond the local combat radius instead of farming recurring waves.
            bool mandatory=objectiveFirst_&&(requiredPost(static_cast<int>(i))||heatObjective);
            if((mandatory&&post<0)||distance<best){post=static_cast<int>(i);best=distance;}}
        if(post>=0)return travel(game,game.mission.objects[post].position);
    }
    int target=-1;double best=1e30;
    for(size_t i=0;i<game.enemies.size();i++){const auto& enemy=game.enemies[i];if(!enemy.definition.enabled||enemy.dead||enemy.removed||enemy.definition.type==13)continue;
        double priority=range(game.player.position,enemy.position);if(enemy.definition.type==12&&(!resourcePosts||evadeClearance_<=0))priority*=.3;if(priority<best){target=static_cast<int>(i);best=priority;}}
    if(target>=0){const auto& enemy=game.enemies[target];Vec3 muzzle=game.player.position;muzzle.y+=150;auto center=enemyCenter(enemy.definition.type,enemy.position);
        double length=range(game.player.position,enemy.position),error=std::remainder(std::atan2(enemy.position.x-game.player.position.x,-(enemy.position.z-game.player.position.z))-game.player.yaw,6.283185307179586);
        auto camera=playerCamera(game.player.position,game.player.yaw+game.cameraYawOffset,game.aimPitch,game.firstPerson,game.mountedVehicle>=0,world);
        double elevation=center.y-camera.eye.y;
        auto aimHeight=[&](CampaignInput& input){
            if(std::abs(elevation)<=500&&std::abs(game.aimPitch)<.02)return true;
            double desired=std::clamp(std::atan2(elevation,range(camera.eye,center)),-1.,1.);
            input.pitch=std::clamp((desired-game.aimPitch)/(1.2*tickSeconds),-1.,1.);
            return std::abs(desired-game.aimPitch)<.12;
        };
        // Grenade-only authored missions cannot use the gun's engagement range.
        double engageRange=ammunition?2100:1500;
        bool pendingGrenade=game.grenadeTicks>0||std::any_of(game.projectiles.begin(),game.projectiles.end(),[&](const auto& projectile){return projectile.grenade&&projectile.owner==game.activeActor();});
        // A grenade arc may clear a wall that blocks a straight gun sight line.
        // Check its actual trajectory before asking the walking pilot to get
        // behind that wall or into contact range with the generator's children.
        if(!ammunition&&!pendingGrenade&&game.grenades>0&&game.grenadeCooldown<=0&&length<2600){
            if(auto heading=grenadeAim(game,world,target)){CampaignInput input;
                double aimError=std::remainder(*heading-game.player.yaw,6.283185307179586);
                input.turn=std::clamp(-aimError/(1.8*tickSeconds),-1.,1.);if(std::abs(aimError)<.06)input.pressed=Grenade;return input;}
        }
        if(length>engageRange||world.raycast(muzzle,center)){auto input=travel(game,enemy.position);
            // A wall-hook plan owns pitch until it is aligned and requested.
            // Combat aiming previously replaced that angle on every frame,
            // leaving the ordinary-input pilot oscillating instead of hooking.
            if(anchorAiming_)return input;
            bool aimed=aimHeight(input);if(aimed&&std::abs(error)<.15&&length<4000&&!world.raycast(muzzle,center)&&ammunition)input.held|=Attack;return input;}
        CampaignInput input;input.turn=std::clamp(-error/(1.8*tickSeconds),-1.,1.);
        bool aimed=aimHeight(input);
        if(aimed&&std::abs(error)<.15&&ammunition){if(game.mountedVehicle>=0)input.held|=Attack|Grenade;else if(game.weaponType!=2||!chargedEnergy(game.chargeTicks))input.held|=Attack;}
        if((enemy.definition.type==15||enemy.definition.type==22||enemy.definition.type==31)&&length<3000)input.right=((game.ticks/90)&1)?-.8:.8;
        if(length<std::max(1000.,std::abs(elevation)/std::tan(.85))&&enemy.definition.type!=12){input.forward=-.7;input.right=((game.ticks/180)&1)?-.4:.4;}
        // Wait for our previous grenade's fuse before spending another on the
        // same target. The authored grenade-only mission has enough ammunition,
        // but a 1.3-second action cooldown is shorter than flight + fuse time.
        // Forecast the actual recovered trajectory instead of blindly tossing
        // grenades into a nearby wall. Only the ordinary turn/throw inputs are
        // sent; no damage, position, ammunition or mission state is changed.
        if(!pendingGrenade&&length>900&&length<1800&&game.grenades>0&&game.grenadeCooldown<=0&&(!ammunition||game.ticks%90==0)){
            if(auto heading=grenadeAim(game,world,target)){
                double aimError=std::remainder(*heading-game.player.yaw,6.283185307179586);
                input.turn=std::clamp(-aimError/(1.8*tickSeconds),-1.,1.);
                if(std::abs(aimError)<.06)input.pressed|=Grenade;
            }
        }
        if(resourcePosts&&evadeClearance_>0&&game.mountedVehicle<0&&threatRange(game.player.position)<std::max(800.,evadeClearance_)){
            // Ordinary collision-checked strafing/backpedalling, not immunity or
            // adjusted enemy AI. Do not back blindly into a wall while firing.
            auto from=game.player.position;double yaw=game.player.yaw-input.turn*1.8*tickSeconds,bestClearance=threatRange(from),s=std::sin(yaw),c=std::cos(yaw);
            for(const auto& axes:std::array<std::array<double,2>,8>{{{-1,0},{-1,-1},{-1,1},{0,-1},{0,1},{1,-1},{1,1},{1,0}}}){
                double norm=std::hypot(axes[0],axes[1]),f=axes[0]/norm,r=axes[1]/norm;Vec3 to{from.x+(s*f-c*r)*450,from.y,from.z+(-c*f-s*r)*450};
                auto floor=world.ground(to,from.y+150);if(!floor)continue;to.y=*floor;if(!navigation_.walkLine(from,to))continue;
                double clearance=threatRange(to);if(clearance>bestClearance){bestClearance=clearance;input.forward=f;input.right=r;}
            }
        }
        return input;
    }
    int post=game.nearbyPost();if(post>=0)return {0,0,0,Attack};
    for(size_t i=0;i<game.posts.size();i++)if(game.mission.objects[i].type==1&&game.mission.objects[i].enabled&&!game.posts[i].active&&!game.posts[i].rising)return travel(game,game.mission.objects[i].position);
    // Original DriveEnemy admits reserved actors only when PointDistance is
    // >1400. That recovered helper measures X only: walking along Z forever
    // cannot bring the next wave in. Leave the spawn's X band using real input.
    for(size_t i=0;i<game.enemies.size();i++)if(const auto& enemy=game.enemies[i];enemy.reservedSpawn){
        if(spawnObject_==static_cast<int>(i))return travel(game,spawnGoal_);
        double side=game.player.position.x>=enemy.definition.position.x?1:-1;
        for(double direction:{side,-side}){auto destination=game.player.position;destination.x=enemy.definition.position.x+direction*1600;
            auto floor=world.ground(destination,game.player.position.y+150);if(!floor)floor=world.ground(destination,32767);
            if(floor){destination.y=*floor;
                if(spawnObject_<0){spawnObject_=static_cast<int>(i);spawnGoal_=destination;}
                if(navigation_.plan(game.player.position,destination)){spawnObject_=static_cast<int>(i);spawnGoal_=destination;return travel(game,destination);}}}
        if(spawnObject_>=0)return travel(game,spawnGoal_);
    }
    for(size_t i=0;i<game.mission.triggers.size();i++){const auto& trigger=game.mission.triggers[i];if(game.triggerRemaining[i]==0||trigger.type!=7)continue;
        int index=trigger.parameters[1];if(trigger.parameters[0]!=1){if(index>=0&&index<static_cast<int>(game.vehicles.size())&&game.mountedVehicle<0){auto position=game.vehicles[index].position;
                if(range(game.player.position,position)<250)return {0,0,0,0,Pickup};return travel(game,position);}continue;}
        if(index<0||index>=static_cast<int>(game.mission.objects.size()))continue;const auto& object=game.mission.objects[index];if(!object.enabled)continue;
        if(object.type==4)return enterArea(game,world,index);
        if(object.type==5){auto destination=object.position;destination.x+=(object.range*8+200);if(auto floor=world.ground(destination,object.position.y+150))destination.y=*floor;return travel(game,destination);}
    }
    return {};
}
CampaignInput RoutePilot::enterArea(const Campaign& game,const CollisionWorld& world,int index){
    if(areaObject_==index)return travel(game,areaGoal_);
    const auto& object=game.mission.objects.at(index);
    // Enter the authored disk rather than an unreachable exact center.
    std::vector<Vec3> entries;double radius=std::max(0,object.range*8-100);
    for(int angle=0;angle<16;angle++){auto point=object.position;point.x+=std::sin(angle*6.283185307179586/16)*radius;point.z+=std::cos(angle*6.283185307179586/16)*radius;
        auto floor=world.ground(point,game.player.position.y+150);if(!floor)floor=world.ground(point,32767);
        if(floor){point.y=*floor;entries.push_back(point);}}
    auto entryCost=[&](Vec3 point){double cost=range(game.player.position,point);
        if(evadeClearance_>0)for(const auto& enemy:game.enemies)if(enemy.definition.enabled&&!enemy.dead&&!enemy.removed&&enemy.definition.type!=13){
            double clearance=std::max(evadeClearance_,enemy.definition.type==12?1100.:enemy.definition.type==14?1400.:0.);
            cost+=std::max(0.,clearance-range(point,enemy.position))*10;
        }return cost;};
    std::stable_sort(entries.begin(),entries.end(),[&](auto a,auto b){return entryCost(a)<entryCost(b);});
    for(auto entry:entries)if(navigation_.plan(game.player.position,entry)){areaObject_=index;areaGoal_=entry;return travel(game,entry);}
    areaObject_=index;areaGoal_=object.position;return travel(game,areaGoal_);
}
}
