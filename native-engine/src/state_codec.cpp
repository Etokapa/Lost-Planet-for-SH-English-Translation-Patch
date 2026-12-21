#include "state_codec.hpp"
#include <algorithm>
#include <cmath>
#define NOMINMAX
#include <Windows.h>
#include <bcrypt.h>
namespace lp {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Vec3,x,y,z)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AimSlot,enabled,rounded,enemy,point,position,distance)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AutoAimState,slots,current,lastTick,cyclePending)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(QuickTurnState,active,vehicle,phase,current,target,next,deltaYaw)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Explorer,position,previous,attempted,yaw,previousYaw,velocityY,grounded,quickTurnState)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionWeapon,type,rounds,position)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionVehicle,type,life,heat,yaw,event,flags,position)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionObject,type,range,enabled,event,army,position)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionEnemy,type,life,speed,power,defence,heat,routine,enabled,range,minHeight,maxHeight,path,cycleOffset,cycle,spare,parent,position,yaw,direction,movement,weapon,forward,reserved,key,number,grenades)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionEvent,number,type,parameters,next,text)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MissionTrigger,event,area,type,parameters,lifetime)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Mission,version,footOffset,fogStart,fogEnd,music,map,clearColor,fogColor,lens,snow,goal,spawn,yaw,life,heat,grenades,scoring,weapons,pickups,vehicles,objects,enemies,events,triggers)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(WeaponSlot,type,rounds,magazine)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(HeatDrop,position,amount,collected,previous,yaw,speed,upLevel,restFrames,onGround,expired)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GroundPickup,definition,enabled)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TestingOptions,invincible,unlimitedHeat,unlimitedAmmo)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AnchorAimPose,pitch,yaw,upperPitch,upperYaw,action,direction)
// Keep the flat versioned wire format without nlohmann's 64-field helper limit.
// One field ledger drives both directions, so a save-only field cannot slip in.
#define LP_PLAYER_FIELDS(X) \
    X(player) X(heatDrops) X(pickups) X(testing) X(mountedVehicle) X(vehicleShotSide) X(vehicleFireTicks) X(vehicleReverse) \
    X(gravityUpper) X(vehicleVerticalTicks) X(vehicleVerticalStep) X(vehicleVerticalTarget) X(vehicleVerticalGrounded) \
    X(postAction) X(postActionTicks) X(postActionReturn) X(grenadeTicks) X(postStart) X(postDestination) X(postStartYaw) X(postTurn) \
    X(inventory) X(activeSlot) X(weaponType) X(pickupTicks) X(pickupState) X(pendingSwap) X(chargeTicks) X(energyChargePhase) X(lastShotWeapon) \
    X(anchorTarget) X(anchorTicks) X(anchorConnected) X(aimPitch) X(previousAimPitch) X(anchorPhase) X(anchorPhaseTicks) \
    X(anchorHead) X(previousAnchorHead) X(anchorDirection) X(anchorStep) X(anchorStepTarget) X(anchorStepEndsFlight) X(anchorStepHooks) X(anchorTravel) \
    X(anchorLaunch) X(anchorYaw) X(anchorPitch) X(anchorAim) X(playerRelativePitch) X(playerRelativeYaw) X(playerPoseDirection) X(movingBackwards) \
    X(firstPerson) X(manualAim) X(controlTypeB) X(cameraYawOffset) X(previousCameraYawOffset) X(autoAim) X(walking) X(firing) X(wallHit) \
    X(health) X(heat) X(rounds) X(magazine) X(grenades) X(shots) X(hits) X(target) X(damageTaken) X(reloadTicks) X(hurtTicks) X(lifeSubTicks) X(lastHeatPickupTick) \
    X(hudHitTick) X(hudLifeBeforeHit) X(hudHitVehicle) \
    X(lastDamage) X(autoRecover) X(walkFrames) X(attackCooldown) X(grenadeCooldown) X(playerHistory) \
    X(reviveTicks) X(recoverTicks) X(lastAttacker) X(hitReactionTicks) X(hitReactionAction)
void to_json(Json& json,const PlayerState& state){json=Json::object();json["personalKills"]=state.personalKills;
#define LP_PLAYER_SAVE(name) json[#name]=state.name;
    LP_PLAYER_FIELDS(LP_PLAYER_SAVE)
#undef LP_PLAYER_SAVE
}
void from_json(const Json& json,PlayerState& state){
    state.personalKills=json.at("personalKills");
#define LP_PLAYER_LOAD(name) json.at(#name).get_to(state.name);
    LP_PLAYER_FIELDS(LP_PLAYER_LOAD)
#undef LP_PLAYER_LOAD
}
#undef LP_PLAYER_FIELDS
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(WormMotion,substep,from,target)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SourceActorMotion,substep,upper,pose,poseFrame,from,target,ending)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(WormState,home,target,generatorPosition,generatorNormal,deathSplash,walkTicks,serialFrame,fixedTarget,attacking,heightReady,active,ignoreBullets,frozen,deadSignal,deferOrder,motion,visual)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SuitArm,framesAfterShot,drawFrame,ready,muzzle,drawMuzzle)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SuitState,landingFrames,jumpFrame,previousPose,previousPoseFrame,motion,arms)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ActorPoseMotion,motion,fromYaw,targetYaw,previousPose,previousPoseFrame)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(QueenState,startCount,serialFrame,active,ignoreBullets,frozen,showLife,visual)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpiderState,stopped,alert,fixedTarget,ignoreBullets,stopFrames,stopCount,walkCount,alertFrames,serialFrame,surface,afterSurface,attackHeading,target,generatorPosition,generatorNormal,lastMove,deathSplash,fromAngles,angles,visual)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CyclopsState,previousAction,frame,substep,upCount,active,ending,found,hit,from,target,fromYaw,targetYaw,fromRoll,targetRoll)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EnemyState,definition,position,previous,bodyAngles,yaw,previousYaw,age,stateTime,angered,health,action,randomStep,dead,removed,attackHit,deathNotified,reservedSpawn,hitPending,impactPosition,impactTick,moveForward,moveRight,shotCooldown,recentDamage,accumulatedDamage,queenStaggered,queenDown,shotSide,guardState,guardTicks,roll,previousRoll,soldierAlert,soldierHit,soldierMoving,soldierLook,soldierAimHistory,soldierWalkFrames,drawYaw,previousDrawYaw,worm,suit,spider,cyclops,nevec,mantis,queen)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GrenadeFlight,ticks,yaw,speed,upper,grounded,from,target)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Projectile,previous,position,velocity,remaining,power,sequence,grenade,weapon,charge,owner,team,flight)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Blast,position,remaining)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PostState,raiseTicks,rising,active,activator,owner,captures,returning,returnAscending,returnStart,returnTicks,returnOwner)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CpuRivalPose,action,frame,direction,pitch,yaw,upperPitch,upperYaw)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CpuRivalState,action,remaining,clock,grenadeDelay,postDelay,post,releases,purposeTagged,destination,heading,enemyUpper,rivalUpper,motionActive,motionGrounded,motionWalking,motionBoundary,motionFrom,motionTarget,motionAttempted,motionFromYaw,motionTargetYaw,frame,walkFrames,poseActive,pose,previousPose)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DuelState,enabled,training,limitTicks,winner,pendingCpuPost,points,displayedPoints,combos,comboFrames,comboPhases,comboBonuses,lastComboBonuses,respawnTicks,deaths,comboAwardTicks,comboInterrupted,spawns,yaws,cpu)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(VehicleState,definition,position,previous,yaw,previousYaw,health,heat,missiles,cooldown,entered,enabled,owner)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(VisualEffect,kind,previous,position,velocity,age,previousAge,settled,footActor)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Effects,active,emitted)
namespace {
void bounded(const Json& state,const char* key,size_t maximum){if(!state.at(key).is_array()||state.at(key).size()>maximum)throw std::runtime_error(std::string("Invalid snapshot collection: ")+key);}
void finite(Vec3 v){if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>10000000)throw std::runtime_error("Invalid snapshot vector");}
void real(double value){if(!std::isfinite(value)||std::abs(value)>1e12)throw std::runtime_error("Invalid snapshot scalar");}
struct CborBounds {
    std::span<const unsigned char> bytes;size_t position{},nodes{};
    void item(unsigned depth=0){
        if(depth>32||++nodes>200000||position>=bytes.size())throw std::runtime_error("CBOR depth/node/truncation limit");
        unsigned tag=bytes[position++],major=tag>>5,argument=tag&31;std::uint64_t value=argument;
        if(argument>=24){if(argument>27)throw std::runtime_error("Unsupported indefinite CBOR item");size_t count=size_t{1}<<(argument-24);
            if(count>bytes.size()-position)throw std::runtime_error("Truncated CBOR value");value=0;while(count--)value=(value<<8)|bytes[position++];}
        if(major<=1)return;
        if(major==2||major==3){if(value>1048576||value>bytes.size()-position)throw std::runtime_error("CBOR string limit");position+=static_cast<size_t>(value);return;}
        if(major==4||major==5){if(value>(major==4?65536u:512u))throw std::runtime_error("CBOR collection limit");
            for(std::uint64_t i=0;i<value*(major==5?2:1);i++)item(depth+1);return;}
        if(major==7){if(argument==20||argument==21||argument==22)return;
            if(argument==25&&((value>>10)&31)!=31)return;
            if(argument==26&&std::isfinite(std::bit_cast<float>(static_cast<std::uint32_t>(value))))return;
            if(argument==27&&std::isfinite(std::bit_cast<double>(value)))return;}
        throw std::runtime_error("Unsupported/non-finite CBOR item");
    }
};
}
Json campaignState(const Campaign& game){
    if(game.activeActor()!=0)throw std::logic_error("Snapshot requires primary actor context");
    Json actors=Json::array();for(int id=0;id<game.actorCount();id++)actors.push_back(game.actor(id));
    Json state{{"schema",nativeStateVersion},{"mission",game.mission},{"actors",actors},{"coop",game.coop},{"duel",game.duel},{"friendlyFire",game.friendlyFire},
        {"missionKey",game.missionKey},{"cyclopsLastPosition",game.cyclopsLastPosition},{"enemies",game.enemies},{"projectiles",game.projectiles},{"blasts",game.blasts},{"effects",game.effects},
        {"posts",game.posts},{"vehicles",game.vehicles},{"assisted",game.assisted},{"eventFlags",game.eventFlags},{"phase",game.phase},{"dialogue",game.dialogue},{"dialogueFaces",game.dialogueFaces},
        {"pendingSuccess",game.pendingSuccess},{"pendingFailure",game.pendingFailure},{"exploration",game.exploration},{"missionCompleted",game.missionCompleted},{"coopDebrief",game.coopDebrief},
        {"kills",game.kills},{"score",game.score},{"ticks",game.ticks},{"emptyEnemyTicks",game.emptyEnemyTicks},{"armClockTicks",game.armClockTicks},{"seconds",game.seconds},{"emptyTime",game.emptyTime},
        {"shotSequence",game.shotSequence},{"rng",game.rng},{"triggerRemaining",game.triggerRemaining},{"objectInside",game.objectInside},{"triggerElapsed",game.triggerElapsed},{"areaWaitTicks",game.areaWaitTicks}};
    if(game.returnToArea)state["returnToArea"]=true;
    return state;
}
void restoreCampaignState(Campaign& game,const Json& state){
    if(state.at("schema")!=nativeStateVersion)throw std::runtime_error("Incompatible snapshot schema");
    const auto& armClock=state.at("armClockTicks");if(!armClock.is_number_integer()||armClock<0||armClock>std::numeric_limits<int>::max())throw std::runtime_error("Invalid weapon clock");
    bounded(state,"actors",2);bounded(state,"enemies",128);bounded(state,"projectiles",4096);bounded(state,"blasts",4096);bounded(state,"posts",256);bounded(state,"vehicles",64);
    for(const auto& actor:state.at("actors"))if(!actor.at("autoAim").at("slots").is_array()||actor.at("autoAim").at("slots").size()!=10)throw std::runtime_error("Invalid auto-aim slot count");
    for(const auto& enemy:state.at("enemies"))if(!enemy.at("suit").at("arms").is_array()||enemy.at("suit").at("arms").size()!=2)throw std::runtime_error("Invalid suit arm count");
    bounded(state,"dialogue",256);bounded(state,"dialogueFaces",256);bounded(state,"triggerRemaining",1024);bounded(state,"triggerElapsed",1024);bounded(state,"areaWaitTicks",1024);bounded(state,"objectInside",256);
    for(const auto& face:state.at("dialogueFaces"))if(!face.is_number_integer()||face< -1||face>3)throw std::runtime_error("Invalid dialogue portrait index");
    const auto& mission=state.at("mission");for(auto key:{"objects","enemies","events","triggers","pickups","vehicles"})bounded(mission,key,1024);
    bool coop=state.at("coop");if(state["actors"].size()!=(coop?2:1))throw std::runtime_error("Invalid snapshot player count");
    for(const auto& actor:state["actors"]){bounded(actor,"heatDrops",30);bounded(actor,"pickups",64);bounded(actor,"inventory",2);bounded(actor,"playerHistory",10);}
    bounded(state.at("effects"),"active",4096);
    // Parse into a temporary. A malformed packet cannot partially corrupt the live world.
    Campaign restored;restored.mission=mission.get<Mission>();
    restored.cyclopsLastPosition=state.at("cyclopsLastPosition").get<Vec3>();finite(restored.cyclopsLastPosition);
    if(coop)restored.enableCoop(CollisionWorld{});
    for(int id=0;id<restored.actorCount();id++)restored.actor(id)=state["actors"][id].get<PlayerState>();
    restored.friendlyFire=state.at("friendlyFire");restored.missionKey=state.at("missionKey");restored.duel=state.at("duel").get<DuelState>();
    restored.ticks=state.at("ticks");
    {const auto& cpu=restored.duel.cpu;finite(cpu.destination);real(cpu.heading);finite(cpu.motionFrom);finite(cpu.motionTarget);finite(cpu.motionAttempted);real(cpu.motionFromYaw);real(cpu.motionTargetYaw);
        if(!cpuRivalDuration(cpu.action)||cpu.remaining<0||cpu.remaining>60||cpu.clock<0||cpu.clock>108003||
           cpu.grenadeDelay< -108003||cpu.grenadeDelay>100||cpu.postDelay< -108003||cpu.postDelay>280||
           cpu.post< -1||cpu.post>=static_cast<int>(restored.mission.objects.size())||cpu.releases<0||cpu.releases>10000||
           cpu.enemyUpper< -100||cpu.enemyUpper>400||cpu.rivalUpper< -100||cpu.rivalUpper>400||(cpu.motionActive&&cpu.clock==0)||cpu.frame<0||cpu.frame>cpu.clock/3+1||cpu.walkFrames<0||cpu.walkFrames>108003)
            throw std::runtime_error("Invalid CPU action checkpoint");
        for(const auto& pose:{cpu.pose,cpu.previousPose}){real(pose.pitch);real(pose.yaw);real(pose.upperPitch);real(pose.upperYaw);
            int frames=pose.action>=0&&pose.action<5?24:pose.action<10&&pose.action>=5?2:pose.action>=10&&pose.action<20?16:pose.action==22?13:0;
            if(!frames||pose.frame<0||pose.frame>=frames||pose.direction< -2||pose.direction>2||pose.pitch< -180||pose.pitch>=180||pose.yaw< -180||pose.yaw>=180||pose.upperPitch< -180||pose.upperPitch>=180||pose.upperYaw< -360||pose.upperYaw>=180)throw std::runtime_error("Invalid CPU pose checkpoint");}}
    if(restored.duel.pendingCpuPost< -1||restored.duel.pendingCpuPost>=static_cast<int>(restored.mission.objects.size())||(restored.duel.pendingCpuPost>=0&&(!restored.duel.enabled||restored.mission.objects[restored.duel.pendingCpuPost].type!=1||!restored.mission.objects[restored.duel.pendingCpuPost].enabled)))throw std::runtime_error("Invalid pending CPU post signal");
    for(int id=0;id<2;id++)if(restored.duel.comboInterrupted[id]&&(!restored.duel.enabled||(restored.duel.training&&id==1)||restored.duel.combos[id]!=0||restored.duel.comboPhases[id]!=2))throw std::runtime_error("Inconsistent pending combo interruption");
    if(restored.duel.enabled){if(!coop||restored.duel.limitTicks<30||restored.duel.limitTicks>108000||restored.duel.winner< -2||restored.duel.winner>1)throw std::runtime_error("Invalid duel snapshot");
        for(int id=0;id<2;id++){finite(restored.duel.spawns[id]);real(restored.duel.yaws[id]);if(restored.duel.points[id]<0||restored.duel.points[id]>100000000||restored.duel.displayedPoints[id]<0||restored.duel.displayedPoints[id]>100000000||restored.duel.respawnTicks[id]<0||restored.duel.respawnTicks[id]>114||
            restored.duel.combos[id]<0||restored.duel.combos[id]>100000||restored.duel.comboFrames[id]<0||restored.duel.comboFrames[id]>70||restored.duel.comboPhases[id]<0||restored.duel.comboPhases[id]>2||
            restored.duel.comboBonuses[id]<0||restored.duel.comboBonuses[id]>100000000||restored.duel.lastComboBonuses[id]<0||restored.duel.lastComboBonuses[id]>100000000||
            restored.duel.comboAwardTicks[id]< -1||restored.duel.comboAwardTicks[id]>restored.ticks||
            (restored.duel.comboAwardTicks[id]>=0&&restored.duel.lastComboBonuses[id]<=0))throw std::runtime_error("Invalid duel resource state");}}
    restored.enemies=state.at("enemies").get<std::vector<EnemyState>>();restored.projectiles=state.at("projectiles").get<std::vector<Projectile>>();
    restored.blasts=state.at("blasts").get<std::vector<Blast>>();restored.effects=state.at("effects").get<Effects>();
    restored.posts=state.at("posts").get<std::vector<PostState>>();restored.vehicles=state.at("vehicles").get<std::vector<VehicleState>>();
    restored.assisted=state.at("assisted");restored.eventFlags=state.at("eventFlags");restored.phase=state.at("phase").get<CampaignPhase>();
    restored.dialogue=state.at("dialogue").get<std::deque<std::string>>();
    restored.dialogueFaces=state.at("dialogueFaces").get<std::deque<int>>();
    if(restored.dialogueFaces.size()>restored.dialogue.size()||std::any_of(restored.dialogueFaces.begin(),restored.dialogueFaces.end(),[](int face){return face< -1||face>3;}))throw std::runtime_error("Invalid dialogue portrait metadata");
    restored.pendingSuccess=state.at("pendingSuccess");restored.pendingFailure=state.at("pendingFailure");
    restored.coopDebrief=state.at("coopDebrief");
    restored.returnToArea=state.value("returnToArea",false);
    restored.exploration=state.at("exploration");restored.missionCompleted=state.at("missionCompleted");
    restored.kills=state.at("kills");restored.score=state.at("score");restored.emptyEnemyTicks=state.at("emptyEnemyTicks");restored.armClockTicks=state.at("armClockTicks");
    restored.seconds=state.at("seconds");restored.emptyTime=state.at("emptyTime");restored.shotSequence=state.at("shotSequence");restored.rng=state.at("rng");
    restored.triggerRemaining=state.at("triggerRemaining").get<std::vector<int>>();restored.objectInside=state.at("objectInside").get<std::vector<bool>>();restored.triggerElapsed=state.at("triggerElapsed").get<std::vector<int>>();
    restored.areaWaitTicks=state.at("areaWaitTicks").get<std::vector<int>>();
    if(restored.triggerRemaining.size()!=restored.mission.triggers.size()||restored.triggerElapsed.size()!=restored.mission.triggers.size()||
       restored.areaWaitTicks.size()!=restored.mission.triggers.size()||restored.objectInside.size()!=restored.mission.objects.size()||restored.posts.size()!=restored.mission.objects.size()||restored.ticks<0||
       restored.armClockTicks<0||static_cast<int>(restored.phase)<0||static_cast<int>(restored.phase)>4)throw std::runtime_error("Inconsistent snapshot world");
    real(restored.seconds);real(restored.emptyTime);
    for(int waited:restored.areaWaitTicks)if(waited<0||waited>=150)throw std::runtime_error("Invalid co-op area wait");
    for(int id=0;id<restored.actorCount();id++){const auto& actor=restored.actor(id);finite(actor.player.position);finite(actor.player.previous);finite(actor.player.attempted);finite(actor.anchorHead);finite(actor.previousAnchorHead);finite(actor.anchorTarget);finite(actor.anchorDirection);finite(actor.postStart);finite(actor.postDestination);
        int respawn=restored.duel.respawnTicks[id];
        if(restored.duel.enabled&&respawn>0&&((respawn>60)!=(actor.health<=0)))throw std::runtime_error("Inconsistent duel death/get-up phase");
        real(actor.player.yaw);real(actor.player.previousYaw);real(actor.aimPitch);real(actor.walkFrames);real(actor.attackCooldown);real(actor.grenadeCooldown);
        real(actor.vehicleVerticalStep);real(actor.vehicleVerticalTarget);
        if(actor.gravityUpper< -100||actor.gravityUpper>400||actor.vehicleVerticalTicks<0||actor.vehicleVerticalTicks>2||
            std::abs(actor.vehicleVerticalStep)>1000000||std::abs(actor.vehicleVerticalTarget)>2147482000.)throw std::runtime_error("Invalid player/suit vertical source state");
        const auto& turn=actor.player.quickTurnState;real(turn.current);real(turn.target);real(turn.next);real(turn.deltaYaw);
        const auto& aim=actor.autoAim;
        if(aim.current< -1||aim.current>=10||aim.lastTick< -1||aim.lastTick>restored.ticks||(aim.current>=0&&!aim.slots[aim.current].enabled))throw std::runtime_error("Invalid auto-aim state");
        std::vector<int> aimEnemies;for(const auto& slot:aim.slots){finite(slot.position);real(slot.distance);
            if(slot.distance<0||(slot.enabled&&(slot.enemy<0||slot.enemy>=static_cast<int>(restored.enemies.size())||slot.point!=0||std::find(aimEnemies.begin(),aimEnemies.end(),slot.enemy)!=aimEnemies.end())))throw std::runtime_error("Invalid auto-aim candidate");
            if(slot.enabled)aimEnemies.push_back(slot.enemy);}
        if(turn.phase<0||turn.phase>2||std::abs(turn.current)>180||std::abs(turn.target)>180||std::abs(turn.next)>180||std::abs(turn.deltaYaw)>3.141592653589793||(!turn.active&&turn.phase))throw std::runtime_error("Invalid quick-turn state");
        if(actor.activeSlot<0||actor.activeSlot>1||actor.weaponType< -1||actor.weaponType>3||actor.health<0||actor.health>100000||actor.heat<0||actor.personalKills<0||actor.personalKills>restored.kills||
           actor.postActionTicks<0||actor.postActionTicks>66||(actor.postAction<0&&(actor.postActionTicks!=0||actor.postActionReturn))||
           actor.mountedVehicle< -1||actor.mountedVehicle>=static_cast<int>(restored.vehicles.size())||actor.postAction< -1||actor.postAction>=static_cast<int>(restored.posts.size())||
           actor.target< -1||actor.target>=static_cast<int>(restored.enemies.size())||actor.vehicleShotSide<0||actor.vehicleShotSide>1||
           static_cast<int>(actor.anchorPhase)<0||static_cast<int>(actor.anchorPhase)>6||actor.reviveTicks<0||actor.reviveTicks>66||actor.recoverTicks<0||actor.recoverTicks>60||actor.lastAttacker< -1||actor.lastAttacker>=restored.actorCount())throw std::runtime_error("Invalid snapshot player state");
        bool onFootReaction=actor.hitReactionAction>=24&&actor.hitReactionAction<=29;
        int suitDuration=actor.hitReactionAction==1020?42:actor.hitReactionAction==1030?51:actor.hitReactionAction==1040?39:-1;
        if(actor.hitReactionTicks<0||actor.hitReactionTicks>(onFootReaction?75:actor.hitReactionAction==34?57:suitDuration))throw std::runtime_error("Invalid hit-reaction state");
        for(const auto& slot:actor.inventory)if(slot.type< -1||slot.type>3||slot.rounds<0||slot.rounds>100000||slot.magazine<0||slot.magazine>1000)throw std::runtime_error("Invalid inventory snapshot");
        if(actor.pickupTicks<0||actor.pickupTicks>15||actor.pickupState<20||actor.pickupState>28||actor.pickupState==25||actor.pendingSwap< -1||actor.pendingSwap>1||
            (actor.pendingSwap>=0&&(actor.pickupState!=20||actor.pendingSwap==actor.activeSlot||actor.pickupTicks<=9||actor.mountedVehicle>=0||actor.inventory[actor.pendingSwap].type<0)))throw std::runtime_error("Invalid pending weapon swap");
        if(actor.rounds<0||actor.rounds>100000||actor.magazine<0||actor.magazine>1000||actor.grenades<0||actor.grenades>40)throw std::runtime_error("Invalid ammunition snapshot");
        if(actor.lifeSubTicks<0||actor.lifeSubTicks>36)throw std::runtime_error("Invalid HUD life subtraction clock");
        if(actor.lastHeatPickupTick< -1||actor.lastHeatPickupTick>restored.ticks)throw std::runtime_error("Invalid heat collection tick");
        if(actor.hudHitTick< -1||actor.hudHitTick>restored.ticks||actor.hudLifeBeforeHit<0||actor.hudLifeBeforeHit>100000||
            actor.hudHitVehicle< -1||actor.hudHitVehicle>=static_cast<int>(restored.vehicles.size()))throw std::runtime_error("Invalid HUD damage sample");
        if(actor.chargeTicks<0||actor.chargeTicks>energyChargeLimitTicks||actor.energyChargePhase<0||actor.energyChargePhase>=energyChargeCycleTicks)throw std::runtime_error("Invalid energy charge clock");
        if(actor.vehicleFireTicks<0||actor.vehicleFireTicks>33||(actor.mountedVehicle<0&&actor.vehicleFireTicks!=0))throw std::runtime_error("Invalid suit firing action clock");
        real(actor.player.velocityY);real(actor.previousAimPitch);real(actor.previousCameraYawOffset);real(actor.cameraYawOffset);finite(actor.anchorStep);finite(actor.anchorStepTarget);real(actor.anchorTravel);real(actor.postStartYaw);real(actor.postTurn);for(auto position:actor.playerHistory)finite(position);
        finite(actor.anchorLaunch);real(actor.anchorYaw);real(actor.anchorPitch);
        real(actor.playerRelativePitch);real(actor.playerRelativeYaw);
        if(actor.playerRelativePitch< -180||actor.playerRelativePitch>=180||actor.playerRelativeYaw< -180||actor.playerRelativeYaw>=180||actor.playerPoseDirection< -2||actor.playerPoseDirection>2)throw std::runtime_error("Invalid player relative pose");
        const auto& anchorPose=actor.anchorAim;real(anchorPose.pitch);real(anchorPose.yaw);real(anchorPose.upperPitch);real(anchorPose.upperYaw);
        if(anchorPose.pitch< -180||anchorPose.pitch>=180||anchorPose.yaw< -180||anchorPose.yaw>=180||anchorPose.direction< -2||anchorPose.direction>2||anchorPose.direction==-1||anchorPose.action!=37+anchorPose.direction||
           anchorPose.upperPitch!=anchorPose.pitch||anchorPose.upperYaw!=anchorPose.yaw-(std::abs(anchorPose.direction)==2?180:std::abs(anchorPose.direction)==1?90:0))throw std::runtime_error("Invalid anchor aiming pose");
        if(std::abs(actor.anchorPitch)>1.000001)throw std::runtime_error("Invalid anchor launch pitch");
        if(actor.anchorTicks<0||actor.anchorTicks>10000000||actor.anchorPhaseTicks<0||actor.anchorPhaseTicks>10000000||
            std::max({std::abs(actor.anchorStep.x),std::abs(actor.anchorStep.y),std::abs(actor.anchorStep.z)})>500)throw std::runtime_error("Invalid anchor source-step state");
        if(actor.anchorTicks>0&&(actor.player.velocityY< -1000||actor.player.velocityY>4000))throw std::runtime_error("Invalid anchor vertical speed");
        for(const auto& pickup:actor.pickups){finite(pickup.definition.position);if(pickup.definition.type<0||pickup.definition.type>4)throw std::runtime_error("Invalid snapshot pickup");}
        for(const auto& drop:actor.heatDrops){finite(drop.position);finite(drop.previous);real(drop.yaw);}
    }
    for(const auto& enemy:restored.enemies){(void)enemyRig(enemy.definition.type);finite(enemy.position);finite(enemy.previous);finite(enemy.bodyAngles);real(enemy.yaw);real(enemy.age);real(enemy.stateTime);real(enemy.roll);real(enemy.previousRoll);
        finite(enemy.impactPosition);
        if(enemy.impactTick< -1||enemy.impactTick>restored.ticks)throw std::runtime_error("Invalid enemy impact tick");
        if(enemy.bodyAngles.x< -180||enemy.bodyAngles.x>=180||enemy.bodyAngles.y< -180||enemy.bodyAngles.y>=180||enemy.bodyAngles.z< -180||enemy.bodyAngles.z>=180)throw std::runtime_error("Invalid enemy body angles");
        finite(enemy.nevec.from);finite(enemy.nevec.target);if(enemy.nevec.substep<0||enemy.nevec.substep>2||enemy.nevec.upper< -100||enemy.nevec.upper>0||enemy.nevec.pose<0||enemy.nevec.pose>11||enemy.nevec.poseFrame<0||enemy.nevec.poseFrame>18)throw std::runtime_error("Invalid Nevec motion state");
        const auto& mantis=enemy.mantis;finite(mantis.motion.from);finite(mantis.motion.target);real(mantis.fromYaw);real(mantis.targetYaw);
        if(mantis.motion.substep<0||mantis.motion.substep>2||mantis.motion.upper< -100||mantis.motion.upper>0||mantis.motion.pose<0||mantis.motion.pose>10||mantis.motion.poseFrame<0||mantis.motion.poseFrame>31||mantis.previousPose<0||mantis.previousPose>10||mantis.previousPoseFrame<0||mantis.previousPoseFrame>31)throw std::runtime_error("Invalid mantis motion state");
        real(enemy.soldierWalkFrames);real(enemy.drawYaw);real(enemy.previousDrawYaw);if(enemy.soldierLook<0||(enemy.definition.type==31?enemy.soldierLook>restored.ticks/3+80:enemy.soldierLook>=80)||enemy.soldierAimHistory<0||enemy.soldierAimHistory>=9||enemy.soldierWalkFrames<0)throw std::runtime_error("Invalid soldier state");
        finite(enemy.worm.home);finite(enemy.worm.target);finite(enemy.worm.generatorPosition);finite(enemy.worm.generatorNormal);finite(enemy.worm.deathSplash);finite(enemy.worm.motion.from);finite(enemy.worm.motion.target);
        if(enemy.worm.motion.substep<0||enemy.worm.motion.substep>2||enemy.worm.walkTicks<0||enemy.worm.walkTicks%3||enemy.worm.serialFrame<0||enemy.worm.serialFrame>33||!std::isfinite(enemy.worm.visual.fromYaw)||!std::isfinite(enemy.worm.visual.targetYaw)||enemy.worm.visual.motion.pose<0||enemy.worm.visual.motion.pose>2||enemy.worm.visual.motion.poseFrame<0||enemy.worm.visual.motion.poseFrame>20||enemy.worm.visual.previousPose<0||enemy.worm.visual.previousPose>2||enemy.worm.visual.previousPoseFrame<0||enemy.worm.visual.previousPoseFrame>20)throw std::runtime_error("Invalid worm state");
        const auto& queen=enemy.queen;const auto& queenPose=queen.visual;finite(queenPose.motion.from);finite(queenPose.motion.target);real(queenPose.fromYaw);real(queenPose.targetYaw);
        if(queen.startCount<0||queen.startCount>21||queen.serialFrame<0||queen.serialFrame>88||queenPose.motion.substep<0||queenPose.motion.substep>2||queenPose.motion.pose<0||queenPose.motion.pose>15||queenPose.motion.poseFrame<0||queenPose.motion.poseFrame>75||queenPose.previousPose<0||queenPose.previousPose>15||queenPose.previousPoseFrame<0||queenPose.previousPoseFrame>75)throw std::runtime_error("Invalid Queen state");
        if(enemy.suit.landingFrames<0||enemy.suit.landingFrames>15||enemy.suit.jumpFrame< -1||enemy.suit.jumpFrame>restored.ticks/3||enemy.suit.previousPose<0||enemy.suit.previousPose>24||enemy.suit.previousPoseFrame<0||enemy.suit.previousPoseFrame>19)throw std::runtime_error("Invalid suit jump state");
        finite(enemy.suit.motion.from);finite(enemy.suit.motion.target);if(enemy.suit.motion.substep<0||enemy.suit.motion.substep>2||enemy.suit.motion.upper< -100||enemy.suit.motion.upper>0||enemy.suit.motion.pose<0||enemy.suit.motion.pose>24||enemy.suit.motion.poseFrame<0||enemy.suit.motion.poseFrame>19)throw std::runtime_error("Invalid enemy suit motion state");
        for(const auto& arm:enemy.suit.arms)if(arm.framesAfterShot<0||arm.framesAfterShot>restored.armClockTicks/3+1||arm.drawFrame<0||arm.drawFrame>arm.framesAfterShot||
            (arm.muzzle&&(arm.ready||arm.framesAfterShot>1))||(!arm.ready&&arm.framesAfterShot>5)||(arm.drawMuzzle&&arm.drawFrame>1))throw std::runtime_error("Invalid suit arm clock/flash state");
        const auto& spider=enemy.spider;const auto& spiderPose=spider.visual;const auto& spiderMotion=spiderPose.motion;
        finite(spider.target);finite(spider.generatorPosition);finite(spider.generatorNormal);finite(spider.lastMove);finite(spider.deathSplash);finite(spider.fromAngles);finite(spider.angles);finite(spiderMotion.from);finite(spiderMotion.target);real(spiderPose.fromYaw);real(spiderPose.targetYaw);
        for(auto angles:{spider.fromAngles,spider.angles})if(angles.x< -180||angles.x>=180||angles.y< -180||angles.y>=180||angles.z< -180||angles.z>=180)throw std::runtime_error("Invalid spider body angles");
        if(spider.stopFrames<0||spider.stopFrames>21||spider.stopCount<0||spider.stopCount>10000000||spider.walkCount<0||spider.walkCount>10000000||spider.alertFrames<0||spider.alertFrames>30||spider.serialFrame<0||spider.serialFrame>35||spider.surface<10||spider.surface>12||spider.afterSurface<10||spider.afterSurface>12||spider.attackHeading< -180||spider.attackHeading>=180||spiderMotion.substep<0||spiderMotion.substep>2||spiderMotion.upper< -100||spiderMotion.upper>0||spiderMotion.pose<0||spiderMotion.pose>7||spiderMotion.poseFrame<0||spiderMotion.poseFrame>23||spiderPose.previousPose<0||spiderPose.previousPose>7||spiderPose.previousPoseFrame<0||spiderPose.previousPoseFrame>23)throw std::runtime_error("Invalid spider state");
        // Worm procEvent reserves even a live/dying/removed slot without
        // changing its enabled/death flags. Preserve that original transient.
        if(enemy.definition.type!=14&&enemy.reservedSpawn&&(enemy.definition.enabled||enemy.dead||enemy.removed))throw std::runtime_error("Invalid reserved enemy state");
        const auto& cyclops=enemy.cyclops;finite(cyclops.from);finite(cyclops.target);real(cyclops.fromYaw);real(cyclops.targetYaw);real(cyclops.fromRoll);real(cyclops.targetRoll);
        if(cyclops.frame<0||cyclops.frame>restored.ticks/3+1||cyclops.substep<0||cyclops.substep>2||cyclops.upCount<0||cyclops.upCount>19||
            (cyclops.previousAction!=0&&(cyclops.previousAction<1200||cyclops.previousAction>1212)))throw std::runtime_error("Invalid Cyclops action state");
        if(enemy.definition.type==23&&cyclops.active&&(enemy.action<1200||enemy.action>1212||enemy.action==1201||enemy.action==1209))throw std::runtime_error("Unsupported active Cyclops action");
        if(enemy.definition.type==23&&((enemy.guardState>=4)!=enemy.dead))throw std::runtime_error("Inconsistent Cyclops incapacitation state");
        if(enemy.guardState<0||enemy.guardState>5||enemy.guardTicks<0||enemy.guardTicks>606)throw std::runtime_error("Invalid guard state");}
    for(const auto& projectile:restored.projectiles){finite(projectile.position);finite(projectile.previous);finite(projectile.velocity);real(projectile.remaining);finite(projectile.flight.from);finite(projectile.flight.target);
        const auto& flight=projectile.flight;if(flight.ticks<0||flight.ticks>=63||flight.yaw< -180||flight.yaw>=180||flight.speed<0||flight.speed>225||flight.upper< -100||flight.upper>100)throw std::runtime_error("Invalid grenade flight snapshot");
        if(projectile.owner< -1||projectile.owner>=restored.actorCount()||projectile.team< -1||projectile.team>=restored.actorCount()||projectile.weapon<0||projectile.weapon>4)throw std::runtime_error("Invalid snapshot projectile");}
    std::array<bool,2> footFlashes{};
    for(const auto& effect:restored.effects.active){
        finite(effect.position);finite(effect.previous);finite(effect.velocity);real(effect.age);real(effect.previousAge);
        if(static_cast<int>(effect.kind)<0||static_cast<int>(effect.kind)>=effectKindCount||effect.footActor< -1||effect.footActor>=restored.actorCount())throw std::runtime_error("Invalid effect kind or owner");
        if(effect.footActor>=0){
            auto& drawn=footFlashes.at(effect.footActor);
            if(drawn||!isMuzzle(effect.kind))throw std::runtime_error("Invalid player muzzle entry");
            drawn=true;
        }
    }
    for(const auto& post:restored.posts)if(post.owner< -1||post.owner>=restored.actorCount()||post.activator< -1||post.activator>=restored.actorCount()||post.captures<0||post.raiseTicks<0||post.raiseTicks>72||
        post.returnStart<0||post.returnStart>72||post.returnTicks<0||post.returnTicks>147||post.returnOwner< -1||post.returnOwner>=restored.actorCount()||
        (!post.returning&&post.returnAscending)||(post.returning&&(post.active||post.returnOwner<0||post.returnTicks>=(post.returnAscending?std::max(3,72-post.returnStart):post.returnStart+3))))throw std::runtime_error("Invalid post ownership/animation");
    for(const auto& vehicle:restored.vehicles){finite(vehicle.position);if(vehicle.owner< -1||vehicle.owner>=restored.actorCount())throw std::runtime_error("Invalid snapshot vehicle owner");
        for(double cooldown:vehicle.cooldown){real(cooldown);if(cooldown<0||cooldown>1.1)throw std::runtime_error("Invalid suit arm cooldown");}}
    restored.hitTracks=std::move(game.hitTracks);game=std::move(restored);
}
std::vector<unsigned char> encodeCampaignState(const Campaign& game){return Json::to_cbor(campaignState(game));}
Json decodeBoundedCbor(std::span<const unsigned char> payload){if(payload.empty()||payload.size()>16*1024*1024)throw std::runtime_error("Invalid CBOR message size");
    CborBounds bounds{payload};bounds.item();if(bounds.position!=payload.size())throw std::runtime_error("Trailing CBOR data");return Json::from_cbor(payload.begin(),payload.end());}
void decodeCampaignState(Campaign& game,std::span<const unsigned char> payload){restoreCampaignState(game,decodeBoundedCbor(payload));}
std::string sha256(std::span<const unsigned char> bytes){
    std::vector<unsigned char> storage;
    BCRYPT_ALG_HANDLE algorithm{};BCRYPT_HASH_HANDLE hash{};
    struct Handles{BCRYPT_ALG_HANDLE& algorithm;BCRYPT_HASH_HANDLE& hash;~Handles(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}} handles{algorithm,hash};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("SHA256 provider unavailable");
    DWORD size=0,written=0;if(BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&written,0)<0)throw std::runtime_error("SHA256 properties unavailable");
    storage.resize(size);std::array<unsigned char,32> digest;
    if(BCryptCreateHash(algorithm,&hash,storage.data(),size,nullptr,0,0)<0||BCryptHashData(hash,const_cast<PUCHAR>(bytes.data()),static_cast<ULONG>(bytes.size()),0)<0||BCryptFinishHash(hash,digest.data(),digest.size(),0)<0)throw std::runtime_error("SHA256 calculation failed");
    constexpr char hex[]="0123456789abcdef";std::string result;for(auto value:digest){result+=hex[value>>4];result+=hex[value&15];}return result;
}
std::string gameplayFingerprint(const std::filesystem::path& root,const Json& manifest){
    Json entries=Json::object();for(const auto& entry:manifest.at("assets")){auto key=entry.at("key").get<std::string>();auto dot=key.find_last_of('.');auto extension=dot==std::string::npos?"":key.substr(dot);
        if(extension==".mdt"){Json mission=Mission::decode(readBinary(root/entry.at("file").get<std::string>()));for(auto& event:mission["events"])event.erase("text");entries[key]=mission;}
        else if(extension==".elv"||extension==".bin")entries[key]=sha256(readBinary(root/entry.at("file").get<std::string>()));}
    for(auto category:{"models","animations"})for(const auto& entry:manifest.at(category))entries[entry.at("key").get<std::string>()]=sha256(readBinary(root/entry.at("file").get<std::string>()));
    auto bytes=Json::to_cbor(entries);return sha256(bytes);
}
}
