#pragma once
#include "core.hpp"

namespace lp {
// Row-major affine transforms, matching the converted Mascot action tables.
using Affine=std::array<double,12>;
struct AnimationSample { int action{};double frame{};bool loop{true}; };
// Native presentation-only rotation around the upper joint, in model axes.
// Original mesh +Z is forward; upload reflects Z into the desktop world.
struct TorsoAim { double yaw{},pitch{}; };
TorsoAim torsoAim(Vec3 origin,Vec3 target,double bodyYaw);
class Skeleton {
    std::vector<Vec3> source_;
    struct Bone { int parent{},length{}; Affine bind{}; };
    std::vector<Bone> bones_;
public:
    explicit Skeleton(const Json& mesh);
    std::vector<Vec3> pose(const Json* animation,int action,double sourceFrame)const;
    // Override only the upper-root subtree; pelvis and leg transforms always
    // come from the base sample, including on the upper-body/weapon meshes.
    std::vector<Vec3> pose(const Json* animation,AnimationSample base,
                           const AnimationSample* upper=nullptr,int upperRoot=2,
                           TorsoAim aim={})const;
};
}
