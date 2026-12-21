#pragma once
namespace lp {
inline int oldSuitDecision(int distance,bool alerted,int choice,int crowdChoice=-1){
    if(!alerted)return choice<10?1107:choice<20?1100:choice<30?1107:choice<50?1106:choice<70?1100:choice<90?1105:1104;
    if(crowdChoice>=0){constexpr int actions[]{1100,1104,1106,1107,1102,1103};return actions[crowdChoice];}
    if(distance>1500)return choice<40?1104:choice<50?1106:choice<60?1107:choice<70?1102:1103;
    if(distance>800)return choice<30?1103:choice<50?1102:choice<80?1103:choice<90?1106:1107;
    return choice<50?1105:choice<60?1103:choice<70?1107:1106;
}
inline double oldSuitDuration(int action){return action==1104||action==1105?1.:action==1106||action==1107?1.4:.1;}
inline int newSuitDecision(int distance,int sourceArea,int choice){
    if(distance>1700)return choice<10?(sourceArea==7?909:904):choice<30?903:choice<50?906:choice<60?902:choice<80?907:903;
    if(distance>600)return choice<30?900:choice<80?903:choice<90?906:907;
    return choice<30?903:choice<50?905:choice<60?906:choice<70?907:903;
}
inline double newSuitDuration(int action){return action==904||action==905?1.:action==906||action==907?1.6:action==908?2.:action==909?1e20:.1;}
}
