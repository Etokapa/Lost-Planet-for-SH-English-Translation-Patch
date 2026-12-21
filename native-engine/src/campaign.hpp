#pragma once
#include "mission.hpp"
#include "grenade_physics.hpp"
#include "skeleton.hpp"
#include "effects.hpp"
#include "weapons.hpp"
#include "enemy_data.hpp"
#include "enemy_bones.hpp"
#include "spider_ai.hpp"
#include "worm_physics.hpp"
#include "cyclops_ai.hpp"
#include "cpu_rival.hpp"
#include "auto_aim.hpp"
#include "anchor_pose.hpp"
#include "player_pose.hpp"
#include "suit_arm.hpp"
#include <deque>

namespace lp {
namespace test {struct QueenReference;struct WormReference;struct SoldierReference;}
enum class CampaignPhase { Playing,Dialogue,Success,Failed,Menu };
enum Action : std::uint32_t { Attack=1u<<6,Reload=1u<<7,Pickup=1u<<8,Grenade=1u<<9,Confirm=1u<<10,Anchor=1u<<11,QuickTurn=1u<<12,AimUp=1u<<13,AimDown=1u<<14,Back=1u<<15,ChangeMode=1u<<16,ToggleAim=1u<<17,MoveCamera=1u<<18,Pause=1u<<19 };
enum class Cue { Shot,Reload,Damage,SpiderDeath,Heat,Pickup,Grenade,Success,Failure,DataPost,SourceEffect };
inline constexpr int footReloadTicks=18,footReloadRefillTick=9;
inline int areaTriggerRadius(std::string_view missionKey,const MissionObject& object){
    // Chapter 1-04's armed garage entrance is the type-4, event-4 object.
    // Include the apron in front of its collision instead of requiring the
    // player to thread into the inner marker after the boss-death sequence.
    return object.range*8+(missionKey=="1-4"&&object.type==4&&object.event==4?320:0);
}
struct SoundCue {Cue kind;int weapon{},actor{-1};SoundCue(Cue cue,int value=0,int owner=-1):kind(cue),weapon(value),actor(owner){} operator Cue()const{return kind;} };
struct CampaignInput { double forward{},right{},turn{};std::uint32_t held{},pressed{};double pitch{}; };
struct WormState {
    Vec3 home{},target{},generatorPosition{},generatorNormal{},deathSplash{};
    int walkTicks{},serialFrame{};bool fixedTarget{},attacking{},heightReady{},active{},ignoreBullets{},frozen{},deadSignal{},deferOrder{};
    WormMotion motion;ActorPoseMotion visual;
};
struct SuitState {int landingFrames{},jumpFrame{-1},previousPose{},previousPoseFrame{};SourceActorMotion motion;std::array<SuitArm,2> arms;};
struct QueenState {int startCount{},serialFrame{};bool active{},ignoreBullets{},frozen{},showLife{true};ActorPoseMotion visual;};
struct EnemyState {
    MissionEnemy definition;
    Vec3 position{},previous{},bodyAngles{};
    double yaw{},previousYaw{},age{},stateTime{},angered{};
    int health{},action{},randomStep{-1};
    bool dead{},removed{},attackHit{},deathNotified{},reservedSpawn{},hitPending{};
    Vec3 impactPosition{};
    int impactTick{-1};
    double moveForward{},moveRight{},shotCooldown{};
    std::deque<std::pair<int,int>> recentDamage;
    int accumulatedDamage{};bool queenStaggered{},queenDown{};
    int shotSide{};
    int guardState{},guardTicks{};double roll{},previousRoll{};
    bool soldierAlert{},soldierHit{},soldierMoving{};int soldierLook{},soldierAimHistory{};double soldierWalkFrames{};
    double drawYaw{},previousDrawYaw{};
    WormState worm;
    SuitState suit;
    SpiderState spider;
    CyclopsState cyclops;
    SourceActorMotion nevec;
    ActorPoseMotion mantis;
    QueenState queen;
    bool emerging()const{return (definition.type==10&&action==104)||(definition.type==11&&action==200);}
    bool bulletImmune()const{return emerging()||((definition.type==10||definition.type==12)&&spider.ignoreBullets)||(definition.type==14&&worm.ignoreBullets)||(definition.type==20&&queen.ignoreBullets);}
    std::pair<int,double> animation(double alpha) const;
};
struct Projectile { Vec3 previous{},position{},velocity{};double remaining{};int power{};std::uint64_t sequence{};bool grenade{};int weapon{},charge{},owner{};int team{-1};GrenadeFlight flight{}; };
struct HeatDrop {
    Vec3 position{};int amount{};bool collected{};
    Vec3 previous{};double yaw{};int speed{},upLevel{},restFrames{120};
    bool onGround{},expired{};
};
struct Blast {Vec3 position{};double remaining{.4};};
// DriveBullet's impact/effect position need not lie on its ray, and is not
// necessarily the point used to order actor/stage candidates.
struct EnemyProjectileHit {Vec3 position{};int priority{};};
struct GroundPickup { MissionWeapon definition;bool enabled{true}; };
struct PlayerAnimation { AnimationSample lower,upper; };
enum class AnchorPhase {Idle,Windup,Extending,Retracting,Pulling,Jumping,Recovering};
struct PostState {int raiseTicks{};bool rising{},active{};int activator{-1};int owner{-1},captures{};
    bool returning{},returnAscending{};int returnStart{},returnTicks{},returnOwner{-1};};
bool advancePostReturn(PostState& post);
struct DuelState {
    bool enabled{},training{};int limitTicks{2700},winner{-2},pendingCpuPost{-1};
    std::array<int,2> points{},displayedPoints{},combos{},comboFrames{},comboPhases{},comboBonuses{},lastComboBonuses{},respawnTicks{},deaths{};
    std::array<int,2> comboAwardTicks{-1,-1};
    std::array<bool,2> comboInterrupted{};
    std::array<Vec3,2> spawns{};std::array<double,2> yaws{};
    CpuRivalState cpu;
};
struct VehicleState {MissionVehicle definition;Vec3 position{},previous{};double yaw{},previousYaw{};int health{},heat{};std::array<int,2> missiles{5,5};std::array<double,2> cooldown{};bool entered{},enabled{true};int owner{-1};};
// All mutable actor-owned state lives here. The world owns enemies/scripts once;
// campaign co-op must not simulate two unrelated Campaign instances.
struct PlayerState {
    static constexpr int maximumHealth=1000;
    Explorer player;
    std::vector<HeatDrop> heatDrops;
    std::vector<GroundPickup> pickups;
    TestingOptions testing;
    int mountedVehicle{-1},vehicleShotSide{},vehicleFireTicks{};bool vehicleReverse{};
    // Serialized vehicleVertical* names are retained for format compatibility;
    // these now hold the common foot/suit/incapacitated-player height substep.
    int gravityUpper{},vehicleVerticalTicks{};
    double vehicleVerticalStep{},vehicleVerticalTarget{};bool vehicleVerticalGrounded{};
    int postAction{-1},postActionTicks{},grenadeTicks{};bool postActionReturn{};
    Vec3 postStart{},postDestination{};double postStartYaw{},postTurn{};
    std::array<WeaponSlot,2> inventory;int activeSlot{},weaponType{-1},pickupTicks{},pickupState{21},pendingSwap{-1},chargeTicks{},lastShotWeapon{};
    int energyChargePhase{}; // Visual cycle keeps advancing even when charge is capped.
    Vec3 anchorTarget{};int anchorTicks{};bool anchorConnected{};double aimPitch{},previousAimPitch{};
    AnchorPhase anchorPhase{AnchorPhase::Idle};int anchorPhaseTicks{};
    Vec3 anchorHead{},previousAnchorHead{},anchorDirection{},anchorStep{},anchorStepTarget{};double anchorTravel{};bool anchorStepEndsFlight{},anchorStepHooks{};
    Vec3 anchorLaunch{};double anchorYaw{},anchorPitch{};
    AnchorAimPose anchorAim;
    float playerRelativePitch{},playerRelativeYaw{};int playerPoseDirection{};bool movingBackwards{};
    bool firstPerson{},manualAim{},controlTypeB{};double cameraYawOffset{},previousCameraYawOffset{};
    AutoAimState autoAim;
    bool walking{},firing{},wallHit{};
    int health{1000},heat{},rounds{},magazine{},grenades{},shots{},hits{},target{-1},personalKills{};
    int damageTaken{},reloadTicks{},hurtTicks{},lastDamage{},lifeSubTicks{};
    int lastHeatPickupTick{-1};
    int hudHitTick{-1},hudLifeBeforeHit{},hudHitVehicle{-1};
    bool autoRecover{};
    double walkFrames{},attackCooldown{},grenadeCooldown{};
    std::deque<Vec3> playerHistory;
    int reviveTicks{},recoverTicks{};
    int lastAttacker{-1};
    int hitReactionTicks{},hitReactionAction{24};
};
std::pair<int,double> vehicleAnimation(const VehicleState& vehicle,const PlayerState* rider,double alpha,bool supportedStride=false);
struct Campaign : PlayerState {
    friend struct test::QueenReference;
    friend struct test::WormReference;
    friend struct test::SoldierReference;
    Mission mission;
    std::vector<EnemyState> enemies;
    std::vector<Projectile> projectiles;
    std::vector<Blast> blasts;
    std::vector<SoundCue> cues;
    Effects effects;
    HitTracks hitTracks;
    bool assisted{};
    std::vector<PostState> posts;
    std::vector<VehicleState> vehicles;
    std::string missionKey{"1-1"};std::uint32_t eventFlags{};
    CampaignPhase phase{CampaignPhase::Playing};
    std::deque<std::string> dialogue;
    // Original MDT message parameters: -1 means text only, 0..3 selects avatar.
    std::deque<int> dialogueFaces;
    bool pendingSuccess{},pendingFailure{},exploration{},missionCompleted{},coopDebrief{};
    bool returnToArea{};
    int kills{},score{},ticks{},emptyEnemyTicks{},armClockTicks{};
    double seconds{},emptyTime{};
    std::uint64_t shotSequence{};
    std::uint64_t rng{};
    std::vector<int> triggerRemaining;
    std::vector<bool> objectInside;
    std::vector<int> triggerElapsed;
    std::vector<int> areaWaitTicks;
    bool coop{},friendlyFire{};
    DuelState duel;
    // GameMain.LastPos is shared by all Cyclops, not per guardian. Only
    // Move1/Move2 and successful down-state floor queries update it.
    Vec3 cyclopsLastPosition{};
    int actorCount()const{return coop?2:1;}
    int activeActor()const{return activeActor_;}
    PlayerState& actor(int index);
    const PlayerState& actor(int index)const;
    void enableCoop(const CollisionWorld& world);
    void enableDuel(const CollisionWorld& world,Vec3 rivalSpawn,double rivalYaw,int seconds,bool training);
    CampaignInput rivalPilot(const CollisionWorld& world);
    void captureCpuPost(int index);
    void processCpuPostSignal();
    bool advanceDuelRespawn(const CollisionWorld& world);
    CampaignInput duelTestPilot(const CollisionWorld& world);
    bool allPlayersDown()const;
    int nearestLivingActor(Vec3 position)const;
    class ActorScope {
        Campaign& game_;int previous_;
    public:
        ActorScope(Campaign& game,int index);
        ~ActorScope();
        ActorScope(const ActorScope&)=delete;ActorScope& operator=(const ActorScope&)=delete;
    };
    void reset(const Mission& source,const CollisionWorld& world,std::uint64_t seed=0x4c505348);
    // Live mission initialization is separate from raw fixture/state reset.
    void initializeMissionEntities(const CollisionWorld& world);
    void initializeMissionEnemies(const CollisionWorld& world);
    bool initializeMissionVehicle();
    void tick(const CollisionWorld& world,const CampaignInput& input,const CampaignInput& partnerInput={});
    void predictMovement(const CollisionWorld& world,const CampaignInput& input,int actorIndex);
    void acknowledge();
    // Original old-suit contact subtracts 500 HP but records authored power_1
    // in the damage/rank counter. An explicit counter also permits zero-power
    // source contacts to interrupt/react without fabricating HP loss.
    void damagePlayer(int amount,int attacker=-1,std::optional<Vec3> origin={},bool heavy=false,std::optional<int> recordedAmount={});
    void damagePlayerContact(int amount,Vec3 origin,bool heavy=false,std::optional<int> recordedAmount={});
    void damagePlayerBlast(Vec3 origin,int attacker=-1,bool charged=false);
    bool damageEnemy(size_t index,int power,bool ignoreDefence=false);
    bool spawnHeat(Vec3 position,int amount,double yaw=0,int speed=0,int upLevel=0);
    void updateHeat(const CollisionWorld& world);
    void updateVitality();
    void applyTesting();
    PlayerAnimation playerAnimation(double alpha,bool supportedStride=false) const;
    double playerUpperYawOffset() const;
    bool usesCpuRivalPose() const;
    int nearbyPost()const;
    int activePosts()const;
    std::optional<int> campaignSecondsLeft()const;
    bool pickupOrSwap(bool allowVehicle=true);
    int nearbyPickup()const;
    void equip(int slot);
    int nearbyVehicle(bool initializing=false)const;
    bool mountOrExit();
    std::optional<EnemyProjectileHit> enemyIntersection(const EnemyState& enemy,Vec3 from,Vec3 to)const;
    std::optional<Vec3> authoredAimPoint(const EnemyState& enemy)const;
    struct AimSolution {Vec3 eye{},viewTarget{},point{},start{};bool locked{},rival{};};
    AimSolution aimSolution(const CollisionWorld& world,Vec3 position,double yaw,double pitch,bool mounted)const;
    std::optional<Vec3> playerProjectileIntersection(const PlayerState& actor,Vec3 from,Vec3 to)const;
    bool enemyBlastIntersection(const EnemyState& enemy,Vec3 origin,double radius)const;
    std::optional<Vec3> enemyHitFlash()const;
    CampaignInput testPilot() const;
private:
    void receivePlayerDamage(int amount,int attacker,bool behind,bool heavy,std::optional<int> recordedAmount);
    void exitVehicle();
    PlayerState secondary_;int activeActor_{};
    void selectActor(int index);
    void tickPlayer(const CollisionWorld& world,const CampaignInput& input);
    CampaignInput updatePlayerView(CampaignInput controls);
    void advancePlayerWalkClock(bool wasWalking);
    void driveCpuRivalMotion();
    bool revivePartner(const CollisionWorld& world);
    int random(int bound);
    void eventChain(size_t index,int depth=0);
    void triggers(const CollisionWorld& world);
    bool coopAreaReady(const CollisionWorld& world,size_t triggerIndex,int objectIndex);
    void updateEnemies(const CollisionWorld& world);
    void orderSpider(EnemyState& enemy);
    void updateSpider(EnemyState& enemy,const CollisionWorld& world);
    void smallAkridContact(EnemyState& enemy,bool sourceCallback);
    void updateMantis(EnemyState& enemy,const CollisionWorld& world);
    void orderMantis(EnemyState& enemy);
    void orderWorm(EnemyState& enemy);
    void updateWorm(EnemyState& enemy,const CollisionWorld& world);
    void wormContact(EnemyState& enemy,bool sourceCallback);
    void updateSoldier(EnemyState& enemy,const CollisionWorld& world);
    void orderNevec(EnemyState& enemy);
    void orderOldSuit(EnemyState& enemy);
    void orderNewSuit(EnemyState& enemy);
    void orderCyclops(EnemyState& enemy);
    bool updateOldSuit(EnemyState& enemy,const CollisionWorld& world);
    bool updateNewSuit(EnemyState& enemy,const CollisionWorld& world);
    CampaignInput prioritizeActions(CampaignInput controls)const;
    bool updateNevec(EnemyState& enemy,const CollisionWorld& world);
    void orderQueen(EnemyState& enemy);
    void updateQueen(EnemyState& enemy,const CollisionWorld& world);
    void updateCyclops(EnemyState& enemy,const CollisionWorld& world);
    void updateDuel(const CollisionWorld& world);
    void awardDuel(int actor,int points,bool combo);
    void penalizeDuelDisplay(int actor,int amount=200);
    void breakDuelCombo(int actor);
    void advanceDuelScoreFrame();
    void completePost(PostState& post);
    void authoredContact(const EnemyState& enemy);
    void updateGenerators();
    void updateProjectiles(const CollisionWorld& world);
    void driveVehicle(const CollisionWorld& world,const CampaignInput& input);
    void drivePlayerHeight(const CollisionWorld& world);
    void beginAnchor(const CollisionWorld& world);
    void driveAnchor(const CollisionWorld& world);
    void acquireTarget(const CollisionWorld& world);
    void shoot(const CollisionWorld& world,int charge=0);
};
void saveCampaignResult(const std::filesystem::path& path,const Campaign& game);
struct MissionResult {int timePoints{},score{},rank{};float killPoints{},damagePenalty{};};
MissionResult missionResult(const Campaign& game);
int enemyPoints(int type);
}
