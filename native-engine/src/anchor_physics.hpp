#pragma once
#include "source_collision.hpp"
namespace lp {
struct AnchorPullEndpoint {Vec3 position{},attempted{};bool finished{},boundary{};};
struct AnchorVerticalEndpoint {Vec3 position{};int upper{};bool grounded{};};
AnchorPullEndpoint sourceAnchorPull(Vec3 position,Vec3 hook,int frame,const CollisionWorld& world,const Mission& mission);
AnchorVerticalEndpoint sourceAnchorVertical(Vec3 position,int upper,bool grounded,const CollisionWorld& world,int footOffset);
// Native Anchor safety sweep; shared source gravity stays unchanged for other actors.
std::optional<Vec3> sweepAnchorBody(const CollisionWorld& world,Vec3 from,Vec3 to);
// DriveOnMain's common player/suit height rule, also used during anchoring.
inline AnchorVerticalEndpoint sourcePlayerVertical(Vec3 position,int upper,bool grounded,const CollisionWorld& world,int footOffset){return sourceAnchorVertical(position,upper,grounded,world,footOffset);}
}
