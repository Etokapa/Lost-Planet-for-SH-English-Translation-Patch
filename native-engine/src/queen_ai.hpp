#pragma once
#include "source_game_angles.hpp"
namespace lp {
inline float queenWrap(float value){return sourceGameWrap(value);}
inline float queenBearing(Vec3 from,Vec3 to){return sourceGameBearing(from,to);}
inline float queenDamageBearing(Vec3 from,Vec3 to){return sourceGameDamageBearing(from,to);}
inline int queenDecision(float error,bool close,int choice){
    if(error< -136)return 605;if(error< -50)return 603;if(error>136)return 604;if(error>50)return 602;
    if(close)return choice<40?606:choice<80?607:choice<85?610:choice<90?611:choice<95?612:613;
    return choice<5?606:choice<10?607:choice<30?610:choice<50?611:choice<75?612:613;
}
}
