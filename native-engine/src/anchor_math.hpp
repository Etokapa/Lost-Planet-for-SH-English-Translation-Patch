#pragma once
#include "core.hpp"
#include <cmath>
namespace lp {
// SDK 12-bit angle/vector quantization observed through the original game's
// TransVector_64. Return native world coordinates (original Z negated).
inline Vec3 sourceAnchorDirection(double yaw,double pitch){
    constexpr double pi=3.141592653589793;
    auto phase=[&](double radians){float degrees=static_cast<float>(std::remainder(radians,2*pi)*180/pi);
        float internal=degrees*(2048.f/180.f);return static_cast<int>(std::floor(static_cast<double>(internal)+.5));};
    auto sine=[](int angle){return static_cast<int>(std::floor(std::sin(angle*3.141592653589793/2048)*4096+.5));};
    auto product=[](int a,int b){return static_cast<int>((static_cast<std::int64_t>(a)*b+2048)>>12);};
    int y=phase(yaw),p=phase(-pitch),sy=sine(y),cy=sine(y+1024),sp=sine(p),cp=sine(p+1024);
    return {product(sy,cp)/4096.,-sp/4096.,-product(cy,cp)/4096.};
}
// Mgr3d.transform for a fresh Y-rotation, with original local coordinates.
// Truncate local components before the fixed-point dot product, then reflect Z.
inline Vec3 sourceYawOffset(Vec3 local,double yaw){
    if(!std::isfinite(yaw)||!std::isfinite(local.x)||!std::isfinite(local.y)||!std::isfinite(local.z)||
       std::max({std::abs(local.x),std::abs(local.y),std::abs(local.z)})>32767)throw std::runtime_error("Invalid source yaw offset");
    auto direction=sourceAnchorDirection(yaw,0);int sine=static_cast<int>(std::floor(direction.x*4096+.5)),cosine=static_cast<int>(std::floor(-direction.z*4096+.5));
    int x=static_cast<int>(local.x),y=static_cast<int>(local.y),z=static_cast<int>(local.z);
    return {static_cast<double>((cosine*x+sine*z+2048)>>12),static_cast<double>(y),static_cast<double>(-((-sine*x+cosine*z+2048)>>12))};
}
inline Vec3 sourceAnchorMove(Vec3 direction,int units){
    auto component=[&](double coefficient){auto fixed=static_cast<int>(std::floor(coefficient*4096+.5));
        return static_cast<double>((static_cast<std::int64_t>(fixed)*units+2048)>>12);};
    return {component(direction.x),component(direction.y),-component(-direction.z)};
}
inline int sourceAnchorDistance(Vec3 head,Vec3 body){
    float x=static_cast<float>(head.x)-static_cast<float>(body.x),y=static_cast<float>(head.y)-static_cast<float>(body.y),z=static_cast<float>(head.z)-static_cast<float>(body.z);
    float squared=x*x+y*y+z*z,distance=static_cast<float>(std::sqrt(squared));
    if(std::isnan(distance))return 0;if(distance>=std::numeric_limits<int>::max())return std::numeric_limits<int>::max();
    return static_cast<int>(distance);
}
// DrawPurePrim type 6 submits its first quad (the original increments the
// primitive count by one). Local vertices are +/-3 wide, Y=-3, Z=0..length.
inline std::array<Vec3,4> anchorRibbon(Vec3 launch,double yaw,double pitch,int length){
    if(!std::isfinite(yaw)||!std::isfinite(pitch)||length<0||length>32767||
       !std::isfinite(launch.x)||!std::isfinite(launch.y)||!std::isfinite(launch.z)||
       std::max({std::abs(launch.x),std::abs(launch.y),std::abs(launch.z)})>1e7)throw std::runtime_error("Invalid anchor ribbon pose");
    auto horizontal=sourceAnchorDirection(yaw,0),vertical=sourceAnchorDirection(0,pitch);
    auto fixed=[](double n){return static_cast<int>(std::floor(n*4096+.5));};
    int s=fixed(horizontal.x),c=fixed(-horizontal.z),sp=fixed(vertical.y),cp=fixed(-vertical.z);
    auto product=[](int a,int b){return (a*b+2048)>>12;};
    std::array<Vec3,4> result;int xs[]{-3,-3,3,3},zs[]{0,length,length,0};
    for(int i=0;i<4;i++){
        int x=(c*xs[i]+product(-s,sp)*-3+product(s,cp)*zs[i]+2048)>>12;
        int y=(cp*-3+sp*zs[i]+2048)>>12;
        int z=(-s*xs[i]+product(-c,sp)*-3+product(c,cp)*zs[i]+2048)>>12;
        result[i]={static_cast<float>(static_cast<float>(launch.x)+x),static_cast<float>(static_cast<float>(launch.y)+y),static_cast<float>(static_cast<float>(launch.z)-z)};
    }return result;
}
}
