#pragma once
#include "cpu_rival_pose.hpp"
namespace lp {
// DriveDummyManPause3 states 0/1/11/12 use the same bins/loops as the
// rival selector, but aim-minus-body rather than body-minus-target.
inline CpuRivalPose sourcePlayerPose(float priorPitch,float priorYaw,float bodyPitch,float bodyYaw,float aimPitch,float aimYaw,int frame,bool moving,bool firing,bool backwards,bool grounded){
    CpuRivalPose prior;prior.pitch=priorPitch;prior.yaw=priorYaw;
    auto pose=cpuRivalMovingPose(prior,aimPitch,aimYaw,bodyPitch,bodyYaw,frame,moving,firing,backwards);
    if(!grounded){pose.action=20;pose.frame=0;pose.upperPitch=pose.upperYaw=0;}
    return pose;
}
}
