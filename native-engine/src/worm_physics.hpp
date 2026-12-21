#pragma once
#include "mission.hpp"
namespace lp {
struct WormMotion {int substep{};Vec3 from{},target{};};
Vec3 sourceWormDisplacement(double yaw,double pitch=0);
Vec3 keepTrilidAboveGround(const CollisionWorld& world,Vec3 position,double homeHeight);
// A 100-ms original transform/collision decision, presented over three 30-Hz
// updates. Do not repeatedly round or resolve collision in those substeps.
Vec3 advanceWormMotion(WormMotion& motion,Vec3 position,double yaw,const CollisionWorld& world,double pitch=0);
Vec3 advanceWormDeath(WormMotion& motion,Vec3 position,const CollisionWorld& world);
}
