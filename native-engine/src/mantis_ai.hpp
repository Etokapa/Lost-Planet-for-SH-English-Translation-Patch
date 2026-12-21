#pragma once
#include <cmath>
namespace lp {
// DriveEnemyOrderCommon truncates the true XZ distance, not PointDistance.
inline int mantisDecision(int distance,int choice){
    if(distance>800)return 204;
    return choice<10?205:choice<20?206:choice<30?207:choice<40?208:choice<70?211:212;
}
inline int mantisActionFrames(int action){
    switch(action){case 200:return 6;case 201:return 1;case 202:return 25;case 204:return 12;
    case 205:case 206:case 207:case 208:return 30;case 210:return 20;case 211:case 212:return 32;default:return 0;}
}
// Preserve source float-degree subtraction/wrap and the strict snap edge.
inline double mantisTurn(double current,double target){
    constexpr double pi=3.141592653589793;
    auto wrap=[](float value){while(value>=180)value-=360;while(value< -180)value+=360;return value;};
    float facing=static_cast<float>(current*180/pi),desired=wrap(static_cast<float>(target*180/pi));
    float delta=wrap(facing-desired);
    return static_cast<double>(wrap(facing-(std::abs(delta)<11.2f?delta:delta/10.f)))*pi/180;
}
}
