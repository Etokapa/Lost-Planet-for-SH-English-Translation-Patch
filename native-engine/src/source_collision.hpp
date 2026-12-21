#pragma once
#include "mission.hpp"
namespace lp {
struct SourceCollisionHit {Vec3 position{},normal{};float distance{};int flags{};};
// Original Mgr3d queries, kept separate from unaudited generic native rays.
std::optional<SourceCollisionHit> sourceCollision(const CollisionWorld& world,Vec3 from,Vec3 to,int layer);
std::optional<float> sourceGround(const CollisionWorld& world,Vec3 position,int ceiling);
// _getElev2 differs from the scalar overload: float X/Z, integer plane
// heights, and angles from the LAST containing triangle, even if its height
// exceeds the ceiling or a different triangle supplies the selected height.
struct SourceSurfaceSample {std::optional<float> height;std::optional<Vec3> angles;};
SourceSurfaceSample sourceGroundSurface(const CollisionWorld& world,Vec3 position,int ceiling);
Vec3 sourceNormalized(Vec3 vector);
// LoadMissonData's last type-6 record defines WallPos/WallDis even disabled.
// DHitWallObj uses float deltas, Java int squared-length conversion and '<'.
// Synthetic native missions with no record remain intentionally unbounded.
bool sourceOutsideBoundary(Vec3 position,const Mission& mission);
struct SourceEnemyStep {Vec3 position{};int upper{};bool wallHit{},boundary{},grounded{};};
// DCSpiderCollisionWall, also called by moving Nevec actions: one height step
// before the segment and a post-recoil floor snap. The rival has a second
// independent height accumulator, handled separately below.
SourceEnemyStep sourceEnemyStep(Vec3 position,Vec3 previous,Vec3 delta,int upper,const CollisionWorld& world,const Mission& mission);
// DVanCollisionWall: PLAYER takes precedence over INVISIBLE regardless of
// distance, no post-recoil floor snap, and Chapter 8 skips the circular limit.
SourceEnemyStep sourceEnemyJumpStep(Vec3 position,Vec3 previous,Vec3 delta,int upper,const CollisionWorld& world,const Mission& mission,bool chapterEight);
struct SourceRivalStep {Vec3 position{},attempted{};int enemyUpper{},rivalUpper{};bool grounded{},wallHit{},boundary{};};
// DCpuCollisionWall has TWO independent height accumulators, queries both wall
// layers by truncated distance, then applies the rival's second height step.
SourceRivalStep sourceRivalStep(Vec3 position,Vec3 previous,Vec3 delta,int enemyUpper,int rivalUpper,bool grounded,const CollisionWorld& world,const Mission& mission);
struct SourceCyclopsStep {Vec3 position{};bool grounded{},wallHit{},boundary{};};
// DCyclopsCollisionWall: floor snap without gravity/foot offset, PLAYER-first
// walls, original circular limit, and no second snap after a 70-unit recoil.
SourceCyclopsStep sourceCyclopsStep(Vec3 position,Vec3 previous,Vec3 delta,const CollisionWorld& world,const Mission& mission);
// Mgr3d.GetCollision: twelve box triangles, float math and integer XZ-distance
// ordering. Unlike a slab test, a segment wholly inside the box is not a hit.
std::optional<SourceCollisionHit> sourceBoxCollision(Vec3 center,Vec3 from,Vec3 to,Vec3 half);
}
