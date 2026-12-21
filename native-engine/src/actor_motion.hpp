#pragma once
#include "core.hpp"
namespace lp {
struct SourceActorMotion {int substep{},upper{},pose{},poseFrame{};Vec3 from{},target{};bool ending{};};
struct ActorPoseMotion {SourceActorMotion motion;double fromYaw{},targetYaw{};int previousPose{},previousPoseFrame{};};
}
