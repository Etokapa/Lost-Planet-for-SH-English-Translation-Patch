#pragma once
#include "core.hpp"
namespace lp {
// DriveEnemyOrderCommon's Cyclops branch. 'open' is isGardState (the
// vulnerable state), despite its misleading original name.
inline int cyclopsDecision(bool found,bool open,int previous,int range,int home,int choice){
    if(found){
        if(home>2000)return 1208;
        if(open){
            if(range>1000){if(choice<20)return previous==1202?1206:1203;if(choice<40)return 1206;if(choice<90)return 1204;return 1200;}
            if(choice<30)return previous==1202?1210:1203;if(choice<40)return 1210;if(choice<80)return 1204;return 1200;
        }
        if(range>1000){if(choice<30)return previous==1203?1206:1202;if(choice<50)return 1206;if(choice<70)return 1207;return 1200;}
        if(choice<40)return previous==1203?1210:1202;if(choice<60)return 1200;if(choice<90)return 1210;return 1200;
    }
    if(choice<70)return previous==(open?1202:1203)?1205:(open?1203:1202);return 1205;
}
struct CyclopsState {
    int previousAction{},frame{},substep{},upCount{};
    bool active{},ending{},found{},hit{};
    Vec3 from{},target{};double fromYaw{},targetYaw{},fromRoll{},targetRoll{};
};
}
