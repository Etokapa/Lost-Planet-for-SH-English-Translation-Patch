#pragma once
#include "source_game_angles.hpp"
namespace lp {
struct AnchorAimPose {float pitch{},yaw{},upperPitch{},upperYaw{};int action{37},direction{};};
inline AnchorAimPose sourceAnchorAimPose(AnchorAimPose prior,float bodyPitch,float bodyYaw,float aimPitch,float aimYaw){
    for(float value:{prior.pitch,prior.yaw,bodyPitch,bodyYaw,aimPitch,aimYaw})if(!std::isfinite(value)||std::abs(value)>1000000.f)throw std::runtime_error("Invalid anchor pose angles");
    float targetPitch=sourceGameWrap(static_cast<float>(static_cast<int>(aimPitch-bodyPitch))),targetYaw=sourceGameWrap(static_cast<float>(static_cast<int>(aimYaw-bodyYaw)));
    float pitchStep=sourceGameWrap(static_cast<float>(static_cast<int>(targetPitch-prior.pitch)));
    // Original state 70 uses the PITCH step for BOTH smoothing increments
    // and thresholds (bytecode fload_1 at 2312). Its duplicate '<65' branch
    // also leaves direction -1 unreachable. Preserve these source quirks.
    bool snap=std::abs(pitchStep)<10;
    prior.pitch=sourceGameWrap(static_cast<float>(static_cast<int>(snap?targetPitch:prior.pitch+pitchStep*85.f/100.f)));
    prior.yaw=sourceGameWrap(static_cast<float>(static_cast<int>(snap?targetYaw:prior.yaw+pitchStep*85.f/100.f)));
    prior.direction=prior.yaw< -131?2:prior.yaw< -65?1:prior.yaw<65?0:-2;
    prior.action=37+prior.direction;prior.upperPitch=prior.pitch;prior.upperYaw=prior.yaw-(std::abs(prior.direction)==2?180:std::abs(prior.direction)==1?90:0);
    return prior;
}
inline int anchorUpperOffset(int action){return action>=35&&action<=39?(action%5-2)*90:0;}
}
