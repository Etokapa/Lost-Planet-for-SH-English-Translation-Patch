#pragma once
#include "core.hpp"
#include <algorithm>
#include <cmath>

namespace lp {
struct SnowVertex {Vec3 position;float opacity;};
// The separate wind sheet in yuki.mtra shifts 20 units per source frame
// over 100-unit repeated tiles. Its 30-frame reset is exactly six tiles.
inline double windSnowPhase(double sourceFrame){
    constexpr double framesPerTile=5.;
    return std::fmod(sourceFrame,framesPerTile)/framesPerTile;
}
inline SnowVertex blendSnowVertex(Vec3 from,Vec3 to,double fraction){
    // The authored snow rig repositions individual flakes when they leave
    // the field. Fade those relocations instead of sweeping them across it.
    if(std::max({std::abs(to.x-from.x),std::abs(to.y-from.y),std::abs(to.z-from.z)})>100.)
        return fraction<.5?SnowVertex{from,float(1.-2.*fraction)}:SnowVertex{to,float(2.*fraction-1.)};
    return {interpolate(from,to,fraction),1.f};
}
// During the initial radio pause the authored spawn has not run its first
// terrain callback. Correct the camera and pose together, without altering
// the recovered simulation, aim, replay or checkpoint state.
inline bool placeSpawnForDisplay(double& y,double floor){
    if(std::abs(y-floor)>150.)return false;
    y=floor;return true;
}

inline double fallingCorpseY(double y,double floor,double seconds){
    if(y<=floor)return y;
    seconds=std::clamp(seconds,0.,3.);
    return std::max(floor,y-2800.*seconds*seconds);
}
// A low step can briefly clear grounded between legacy 10 Hz samples.
// Use the surface at the interpolated horizontal point for both the camera
// and the occupied suit. Taper the correction at the edge of a real drop.
inline bool placeVitalStrideForDisplay(double& y,double floor){
    const double gap=y-floor;
    if(std::abs(gap)>=100.)return false;
    y-=gap*std::clamp((100.-std::abs(gap))/55.,0.,1.);
    return true;
}

// Chryatis's broad stance samples four corners, not a single triangle normal.
// Coordinates below are in the renderer's reflected local-Z basis.
template<class Ground> std::array<double,2> chryatisSlope(Vec3 root,double yaw,Ground&& ground){
    const double c=std::cos(yaw),s=std::sin(yaw);
    auto h=[&](double x,double z){return ground(Vec3{root.x+c*x-s*z,root.y,root.z+s*x+c*z}).value_or(root.y);};
    double fl=h(-300,-300),fr=h(300,-300),bl=h(-300,300),br=h(300,300);
    auto tilt=[](double rise){return std::clamp(std::atan2(rise,1200.),-.87,.87);};
    return {tilt(bl+br-fl-fr),tilt(fr+br-fl-bl)};
}
}
