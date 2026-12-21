#pragma once
#include "anchor_math.hpp"

namespace lp {
// DNevecDead: frame zero on the first dispatch, ignore textures from frame 15,
// remove at frame 18 (before the nominal 19-frame action has elapsed).
struct SoldierDeathSample {double frame{};bool frozen{},enabled{true};};
inline SoldierDeathSample soldierDeathSample(double stateTime,double alpha=0){
    double elapsed=std::max(0.,stateTime-tickSeconds);
    int frame=static_cast<int>(std::min(18.,std::floor(elapsed*10+1e-8)));
    return {std::clamp(elapsed*10+alpha/3.,0.,18.),frame>=15,frame<18};
}
// DVitalDead/DBandaroVitalDead request splash type 1 at authored source frames.
// Both routines omit adding the actor root at frame 3; preserve that original
// world-origin request rather than silently representing it as a local offset.
inline std::optional<Vec3> enemySuitDeathExplosion(int type,int frame,Vec3 root,double yaw){
    if(type!=22&&type!=31)throw std::runtime_error("Invalid suit death type");
    if(!std::isfinite(yaw)||!std::isfinite(root.x)||!std::isfinite(root.y)||!std::isfinite(root.z)||
       std::max({std::abs(root.x),std::abs(root.y),std::abs(root.z)})>1e7)throw std::runtime_error("Invalid suit death pose");
    if(frame==3)return Vec3{0,150,0};
    int x=0,y=0;
    if(type==22){if(frame==0||frame==11){x=-100;y=100;}else if(frame==7){x=100;y=50;}else if(frame==15)x=100;else return {};}
    else {if(frame==5){x=100;y=50;}else if(frame==7){x=-100;y=100;}else return {};}
    auto forward=sourceAnchorDirection(yaw,0);
    int sine=static_cast<int>(std::floor(forward.x*4096+.5)),cosine=static_cast<int>(std::floor(-forward.z*4096+.5));
    int rx=(cosine*x+2048)>>12,rz=(-sine*x+2048)>>12;
    return Vec3{static_cast<float>(static_cast<float>(root.x)+rx),static_cast<float>(static_cast<float>(root.y)+y),static_cast<float>(static_cast<float>(root.z)-rz)};
}
}
