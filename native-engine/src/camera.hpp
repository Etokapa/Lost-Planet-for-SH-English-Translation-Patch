#pragma once
#include "core.hpp"
#include <cmath>
#include <stdexcept>
#include <optional>

namespace lp {
struct FreeCamera {
    bool active{};Vec3 eye{};double yaw{},pitch{};
    void start(Vec3 from,Vec3 to){eye=from;yaw=std::atan2(to.x-from.x,from.z-to.z);
        pitch=std::atan2(to.y-from.y,std::hypot(to.x-from.x,to.z-from.z));active=true;}
    Vec3 direction()const{return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};}
    Vec3 target()const{auto d=direction();return {eye.x+d.x,eye.y+d.y,eye.z+d.z};}
    void move(double seconds,double forward,double right,double up,double turn,double tilt,bool fast){
        yaw=std::remainder(yaw+turn,6.283185307179586);pitch=std::clamp(pitch+tilt,-1.55,1.55);
        auto f=direction();double distance=std::clamp(seconds,0.,.1)*(fast?4800:1200);
        eye={eye.x+distance*(f.x*forward-std::cos(yaw)*right),eye.y+distance*(f.y*forward+up),eye.z+distance*(f.z*forward-std::sin(yaw)*right)};
    }
};
// GameMain/Mgr3d use Rz(180) * Ry(-yaw), positive camera Z and
// screen Y down. World simulation uses ELV coordinates (game Z negated).
// Retain the original screen-X sign when converting to OpenGL's -Z camera.
// A conventional right-handed lookAt here mirrors the entire level.
inline std::array<float,16> gameView(Vec3 eye,Vec3 target){
    Vec3 f{target.x-eye.x,target.y-eye.y,target.z-eye.z};
    double length=std::sqrt(f.x*f.x+f.y*f.y+f.z*f.z);
    if(length<1e-9)throw std::runtime_error("Degenerate game camera");
    f={f.x/length,f.y/length,f.z/length};double side=std::hypot(f.x,f.z);
    if(side<1e-9)throw std::runtime_error("Vertical game camera");
    Vec3 right{f.z/side,0,-f.x/side},up{-f.x*f.y/side,side,-f.z*f.y/side};
    auto dot=[](Vec3 a,Vec3 b){return static_cast<float>(a.x*b.x+a.y*b.y+a.z*b.z);};
    return {static_cast<float>(right.x),static_cast<float>(up.x),static_cast<float>(-f.x),0,
            static_cast<float>(right.y),static_cast<float>(up.y),static_cast<float>(-f.y),0,
            static_cast<float>(right.z),static_cast<float>(up.z),static_cast<float>(-f.z),0,
            -dot(right,eye),-dot(up,eye),dot(f,eye),1};
}
inline std::array<float,16> cameraAttached(Vec3 eye,Vec3 target,double distance=254){
    auto view=gameView(eye,target);
    Vec3 forward{-view[2],-view[6],-view[10]};
    return {-view[0],-view[4],-view[8],0,view[1],view[5],view[9],0,view[2],view[6],view[10],0,
        static_cast<float>(eye.x+forward.x*distance),static_cast<float>(eye.y+forward.y*distance),static_cast<float>(eye.z+forward.z*distance),1};
}
inline std::optional<std::array<double,2>> radarOffset(Vec3 center,double yaw,Vec3 point,double range=3072){
    double x=point.x-center.x,z=point.z-center.z;if(range<=0||std::hypot(x,z)>range)return {};
    return std::array<double,2>{(-std::cos(yaw)*x-std::sin(yaw)*z)/range,(-std::sin(yaw)*x+std::cos(yaw)*z)/range};
}
}
