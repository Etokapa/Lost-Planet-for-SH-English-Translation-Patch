#pragma once
#include "mission.hpp"
namespace lp {
// Persist the partial 100-ms source step: interpolation must not apply gravity
// or collide again after restoring a checkpoint partway through that step.
struct GrenadeFlight {
    int ticks{},yaw{},speed{225},upper{100};
    bool grounded{};
    Vec3 from{},target{};
};
struct GrenadeAdvance { Vec3 position{};bool detonate{},expired{}; };
// MoveMan3 state 13 vs DCpuRivalThrowGrenade: the CPU releases at frame 5,
// not player frame 4, with no local forward offset, and ends at frame 11.
inline int grenadeActionTicks(bool cpu){return cpu?36:39;}
inline int grenadeReleaseTicks(bool cpu){return cpu?21:27;}
Vec3 grenadeHandPosition(Vec3 body,double bodyYaw,bool cpu=false);
int grenadeLaunchYaw(double aimYaw);
GrenadeAdvance advanceGrenade(GrenadeFlight& flight,Vec3 position,const CollisionWorld& world,int chapter);
}
