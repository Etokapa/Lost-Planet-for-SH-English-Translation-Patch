#pragma once
#include "mission.hpp"
#include "cpu_rival_pose.hpp"
namespace lp {
struct CpuRivalState {
    int action{1001},remaining{},clock{},grenadeDelay{},postDelay{},post{-1},releases{};
    bool purposeTagged{};
    Vec3 destination{};
    double heading{};
    int enemyUpper{},rivalUpper{};
    bool motionActive{},motionGrounded{},motionWalking{},motionBoundary{};
    Vec3 motionFrom{},motionTarget{},motionAttempted{};
    double motionFromYaw{},motionTargetYaw{};
    int frame{},walkFrames{};bool poseActive{};
    CpuRivalPose pose{},previousPose{};
};
void advanceCpuRivalPose(CpuRivalState& state);
// DriveEnemyOrderCommon type 30 forcibly selects purpose 0 after consuming
// DCpuSetPurpose's RNG draw. Do not invent a periodic opponent/post/ammo cycle.
inline int cpuRivalDecision(int choice,int postDelay,int grenadeDelay,double cameraDistance){
    if(choice<20)return 1001;
    if(choice<40)return 1008;
    if(choice<60)return 1009;
    if(choice<62)return postDelay<0?1011:1001;
    return cameraDistance<2000&&grenadeDelay<0?1004:1001;
}
inline int cpuRivalDuration(int action){
    switch(action){case 1001:return 60;case 1008:case 1009:return 30;
    case 1004:return 36;case 1012:return 15;case 1011:return 3;default:return 0;}
}
}
