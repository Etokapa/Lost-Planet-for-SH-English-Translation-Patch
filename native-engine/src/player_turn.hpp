#pragma once
#include <cmath>
namespace lp {
inline float sourceTurnAngle(float value){
    while(value>=180.f)value-=360.f;
    while(value< -180.f)value+=360.f;
    return value;
}
// MoveMan3 truncates both the difference and resulting yaw; MoveVital3 keeps
// floats. Preserve Java operation order, including the strict 20-degree snap.
inline float sourceTurnStep(float current,float target,bool vehicle){
    float difference=target-current;
    difference=sourceTurnAngle(vehicle?difference:static_cast<float>(static_cast<int>(difference)));
    float result=std::abs(difference)<20.f?target:current+difference*80.f/100.f;
    return sourceTurnAngle(vehicle?result:static_cast<float>(static_cast<int>(result)));
}
struct QuickTurnState {
    bool active{},vehicle{};int phase{};
    float current{},target{},next{};double deltaYaw{};
    // Recorded GameMain poses confirm that native gameplay yaw is already in
    // the original convention. The renderer owns the mesh/ELV reflection.
    static float sourceYaw(double yaw){return sourceTurnAngle(static_cast<float>(std::fmod(yaw,6.283185307179586)*180/3.141592653589793));}
    void request(double yaw,bool suit){
        float prior=active&&vehicle==suit?target:sourceYaw(yaw);
        current=sourceYaw(yaw);vehicle=suit;
        target=sourceTurnAngle(suit?prior+180.f:static_cast<float>(static_cast<int>(prior+180.f)));
        active=true;phase=0;
    }
    void advance(double& yaw){
        if(!active)return;
        if(phase==0){next=sourceTurnStep(current,target,vehicle);deltaYaw=sourceTurnAngle(next-current)*3.141592653589793/180;}
        // Three actual 30-Hz simulation steps per recovered 100-ms endpoint;
        // rendering then interpolates these poses at 60 FPS or uncapped.
        yaw+=deltaYaw/3;
        if(++phase==3){phase=0;current=next;if(current==target)active=false;}
    }
};
}
