#pragma once
#include "core.hpp"
#include <cmath>
namespace lp {
inline float sourceGameWrap(float value){while(value>=180)value-=360;while(value< -180)value+=360;return value;}
inline float sourceGameAtan(float value){return static_cast<float>(std::atan(static_cast<double>(value))*180/3.141592653589793);}
// Original Mgr3d.Atan2(vector,vector), in native world coordinates. The mixed
// quadrant constants and one-unit substitutions on zero axes are intentional.
inline float sourceGameBearing(Vec3 from,Vec3 to){
    float x=static_cast<float>(to.x)-static_cast<float>(from.x),z=static_cast<float>(to.z)-static_cast<float>(from.z);
    if(x==0&&z==0)return 0;float ax=std::abs(x),az=std::abs(z);if(x==0){x=1;ax=1;}if(z==0){z=1;az=1;}
    float result;
    if(x>0&&z<0)result=sourceGameAtan(ax/az);
    else if(x>0&&z>0)result=sourceGameAtan(az/ax)+static_cast<float>(3.141592653589793/2)+90.f-1.f;
    else if(x<0&&z>0)result=sourceGameAtan(ax/az)+static_cast<float>(3.141592653589793)+180.f-4.f;
    else result=sourceGameAtan(az/ax)+static_cast<float>(3.141592653589793*3/2)+270.f-5.f;
    return sourceGameWrap(result);
}
// Scalar Mgr3d overload used after subtracting original (unreflected) vectors.
inline float sourceGameDamageBearing(Vec3 from,Vec3 to){
    float x=static_cast<float>(to.x)-static_cast<float>(from.x),z=-(static_cast<float>(to.z)-static_cast<float>(from.z));
    if(x==0&&z==0)return 0;float ax=std::abs(x),az=std::abs(z);if(x==0){x=1;ax=1;}if(z==0){z=1;az=1;}
    float result;
    if(x>0&&z>0)result=sourceGameAtan(ax/az);
    else if(x<0&&z>0)result=sourceGameAtan(az/ax)+static_cast<float>(3.141592653589793/2)+270.f;
    else if(x<0&&z<0)result=sourceGameAtan(ax/az)+static_cast<float>(3.141592653589793)+90.f;
    else result=sourceGameAtan(az/ax)+static_cast<float>(3.141592653589793*3/2)+180.f;
    return sourceGameWrap(result);
}
}
