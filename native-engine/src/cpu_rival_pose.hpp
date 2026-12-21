#pragma once
#include "source_game_angles.hpp"
namespace lp {
struct CpuRivalPose {
    int action{2},frame{},direction{};
    float pitch{},yaw{},upperPitch{},upperYaw{};
};
inline int cpuRivalUpperOffset(int action){
    return (action>=0&&action<20||action>=35&&action<=39)?(action%5-2)*90:0;
}
// _RivalMoveAnimComon: integer wrapping both before and after 85% smoothing.
// Its stored upper angles are retained as state, not invented bone rotations:
// the original DrawObj ignores upperAng; SetRivalAnim rotates the upper object.
inline CpuRivalPose cpuRivalMovingPose(CpuRivalPose prior,float bodyPitch,float bodyYaw,float tagPitch,float tagYaw,int walkFrame,bool moving,bool firing,bool backwards){
    auto target=[](float body,float tag){return sourceGameWrap(static_cast<float>(static_cast<int>(body-tag)));};
    auto smooth=[](float current,float goal){float difference=sourceGameWrap(static_cast<float>(static_cast<int>(goal-current)));
        float next=std::abs(difference)<10.f?goal:current+difference*85.f/100.f;
        return sourceGameWrap(static_cast<float>(static_cast<int>(next)));};
    prior.pitch=smooth(prior.pitch,target(bodyPitch,tagPitch));prior.yaw=smooth(prior.yaw,target(bodyYaw,tagYaw));
    prior.direction=prior.yaw< -131?2:prior.yaw< -65?1:prior.yaw<65?0:prior.yaw<131?-1:-2;
    prior.action=prior.direction+2+(moving?10:0)+(firing?5:0);
    prior.frame=moving?(backwards?15-walkFrame%16:walkFrame%16):firing?walkFrame%2:walkFrame%24;
    prior.upperPitch=prior.pitch;prior.upperYaw=prior.yaw-(std::abs(prior.direction)==2?180:std::abs(prior.direction)==1?90:0);
    return prior;
}
}
