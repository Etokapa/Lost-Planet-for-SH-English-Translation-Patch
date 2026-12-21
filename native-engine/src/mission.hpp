#pragma once
#include "core.hpp"
#include "player_turn.hpp"
#include <optional>
#include <span>

namespace lp {
// Layouts recovered from GameMain.LoadMissonData and Mgr3d.LoadFieldElevData.
// Positions use collision/render coordinates (the mission file's Z is negated).
struct MissionWeapon { int type{}, rounds{}; Vec3 position{}; };
struct MissionVehicle { int type{}, life{}, heat{}, yaw{}, event{}, flags{}; Vec3 position{}; };
struct MissionObject { int type{}, range{}, enabled{}, event{}, army{}; Vec3 position{}; };
struct MissionEnemy {
    int type{}, life{}, speed{}, power[3]{}, defence{}, heat{}, routine{}, enabled{};
    int range{}, minHeight{}, maxHeight{}, path{}, cycleOffset{}, cycle{}, spare{}, parent{};
    Vec3 position{};
    int yaw{}, direction{}, movement{}, weapon{}, forward{}, reserved{}, key{}, number{}, grenades{};
};
struct MissionEvent { int number{}, type{}; std::array<int,6> parameters{}; int next{}; std::string text; };
struct MissionTrigger { int event{}, area{}, type{}; std::array<int,6> parameters{}; int lifetime{}; };
struct Mission {
    int version{}, footOffset{}, fogStart{}, fogEnd{}, music{}, map{};
    std::uint32_t clearColor{}, fogColor{};
    bool lens{}, snow{};
    Vec3 goal{}, spawn{}; int yaw{}, life{}, heat{}, grenades{};
    // Header entry 3 is anchorFlag, between rank boundaries and score factors.
    // Synthetic/native arenas allow anchors unless an authored MDT overrides it.
    std::array<int,10> scoring{0,0,0,1};
    bool canAnchor()const{return scoring[3]==1;}
    std::array<MissionWeapon,2> weapons{};
    std::vector<MissionWeapon> pickups;
    std::vector<MissionVehicle> vehicles;
    std::vector<MissionObject> objects;
    std::vector<MissionEnemy> enemies;
    std::vector<MissionEvent> events;
    std::vector<MissionTrigger> triggers;
    static Mission decode(std::span<const unsigned char> bytes);
};
struct CollisionTriangle { int flags{}; std::array<Vec3,3> vertices{}, expanded{}; Vec3 normal{}, minimum{}, maximum{}; };
struct CollisionPath { int index{}; struct Segment { Vec3 from{}, to{}, normal{}; int flags{}; }; std::vector<Segment> segments; };
struct CollisionPoint { int index{}; Vec3 position{}, normal{}; int flags{}; };
struct CollisionArea { int index{}, flags{}; std::array<Vec3,4> corners{}; int minY{},maxY{}; };
struct CollisionWorld {
    // Ground, upper ground, visible walls, invisible walls, player-only walls.
    // GameMain's body queries use CollisionPlayerWall + CollisionInvisibleWall;
    // Mgr3d does not fold fieldVisibleWall into either of those collections.
    static constexpr std::uint32_t playerBodyLayers=(1u<<3)|(1u<<4);
    std::array<std::vector<CollisionTriangle>,5> layers;
    std::vector<CollisionPath> paths;
    std::vector<CollisionPoint> points;
    std::vector<CollisionArea> areas;
    static CollisionWorld decode(std::span<const unsigned char> bytes);
    std::optional<double> ground(Vec3 position,double ceiling) const;
    std::optional<double> raycast(Vec3 from,Vec3 to,std::uint32_t layerMask=7) const;
    Vec3 move(Vec3 from,Vec3 delta,double radius=35,double height=160,bool allowFall=false,std::uint32_t layerMask=28,bool followGround=true) const;
};
std::vector<unsigned char> readBinary(const std::filesystem::path& path);
const Json& assetByKey(const Json& entries,const std::string& key);
struct Explorer {
    Vec3 position{}, previous{},attempted{}; double yaw{},previousYaw{};
    double velocityY{};bool grounded{true};
    QuickTurnState quickTurnState;
    void reset(const Mission& mission,const CollisionWorld& world);
    void turn(double input,bool quickTurn,bool vehicle=false);
    // Shared kinematic step; campaign owns action and damage state.
    // Campaign owns recovered source-rate height stepping. Standalone preview
    // callers may retain the simple kinematic vertical solver.
    void tick(const CollisionWorld& world,double forward,double right,double turn,bool quickTurn=false,bool solveVertical=true);
};
}
