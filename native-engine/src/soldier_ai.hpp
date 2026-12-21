#pragma once
#include "source_game_angles.hpp"
#include <cmath>
#include <stdexcept>
namespace lp {
// DriveEnemyOrderCommon clears TempOrderAng before getAngFromDirection. That
// recovered method normalizes the supplied output rather than returning its
// computed scratch angles; the alerted branch's pitch therefore remains zero.
// Initial detection still explicitly obtains Atan2 and truncates before wrap.
inline bool nevecPerception(bool found,bool hit,float distance,float bearing,float facing){
    if(!std::isfinite(distance)||!std::isfinite(bearing)||!std::isfinite(facing)||std::abs(bearing)>720||std::abs(facing)>720)throw std::runtime_error("Invalid Nevec perception inputs");
    if(found)return distance<3000.f;
    if(hit)return true;
    int angle=static_cast<int>(bearing-facing);while(angle>=180)angle-=360;while(angle< -180)angle+=360;
    return distance<2000.f&&std::abs(angle)<45;
}
inline float nevecWorldDistance(Vec3 player,Vec3 enemy){
    float x=static_cast<float>(player.x)-static_cast<float>(enemy.x),y=static_cast<float>(player.y)-static_cast<float>(enemy.y),z=static_cast<float>(player.z)-static_cast<float>(enemy.z);
    return static_cast<float>(std::sqrt(static_cast<double>(x*x+y*y+z*z)));
}
inline bool nevecWorldPerception(bool found,bool hit,Vec3 player,Vec3 enemy,float facing){
    return nevecPerception(found,hit,nevecWorldDistance(player,enemy),sourceGameBearing(enemy,player),facing);
}
// GameMain.NevecInt. Character is determined by nearby squad size, not a new RNG.
inline int nevecDecision(int character,bool found,int movement,double range,bool grenade,int choice){
    if(!found){if(movement==11||range>100)return 716;
        return choice<20?716:choice<45?712:choice<70?716:choice<90?710:711;}
    if(character!=1&&range<1000&&grenade)return character==2?720:721;
    if(movement==11)return 717;
    if(character==1){if(range<600)return choice<35?719:choice<50?717:choice<70?719:710;
        if(choice<90)return choice<10?717:choice<20?712:choice<30?727:choice<40?724:choice<50?728:choice<60?724:choice<70?717:choice<80?726:727;
        // Deliberate fall-through to character 0 in the original switch.
        if(range<1000&&grenade)return 721;
    }
    if(character!=2){if(range<600)return choice<35?721:choice<50?717:choice<70?719:710;
        return choice<30?717:choice<60?722:choice<80?727:719;}
    if(range<600)return choice<35?724:choice<50?721:choice<70?727:724;
    return choice<20?726:choice<40?727:choice<60?721:choice<70?722:choice<80?727:724;
}
inline double nevecDuration(int action){switch(action){
    case 711:case 714:return 2.;case 710:case 713:case 717:case 720:case 722:case 724:return 1.;
    case 719:return .3;case 716:return .1;default:return .5;}}
}
