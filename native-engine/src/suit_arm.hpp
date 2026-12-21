#pragma once
#include <limits>
namespace lp {
struct SuitArm {
    int framesAfterShot{},drawFrame{};
    bool ready{true},muzzle{},drawMuzzle{};
};
inline void fireSuitArm(SuitArm& arm){arm.framesAfterShot=arm.drawFrame=0;arm.ready=false;arm.muzzle=arm.drawMuzzle=true;}
// GameProc draws before advancing these counters. Retain that draw sample
// through all three desktop updates, including the frame that clears muzzle.
inline void finishSuitArmFrame(SuitArm& arm,bool enabled){
    arm.drawFrame=arm.framesAfterShot;arm.drawMuzzle=arm.muzzle;
    if(!enabled)return;
    if(arm.framesAfterShot<std::numeric_limits<int>::max())++arm.framesAfterShot;
    if(arm.framesAfterShot>1)arm.muzzle=false;
    if(arm.framesAfterShot>5)arm.ready=true;
}
}
