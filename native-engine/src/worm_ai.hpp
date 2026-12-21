#pragma once
namespace lp {
// GameMain.DriveEnemyOrderCommon, type 14. Keep real XZ distance distinct from
// its quirked PointDistance branch; source frame gates are per enemy slot.
inline int wormDecision(int realDistance,double homeDistance,double decisionDistance,int walkFrames,bool targetHeight,int sourceFrame,int index){
    if(homeDistance>3000||realDistance>2500)return 504;
    bool gate=sourceFrame%15==(index*3)%15;
    if(decisionDistance<350)return walkFrames>30&&targetHeight&&gate?501:503;
    if(decisionDistance<450)return 500;
    if(decisionDistance<500)return gate?501:503;
    return 503;
}
}
