#include "campaign.hpp"
#include <algorithm>

namespace lp {
int enemyPoints(int type){
    switch(type){case 10:return 20;case 11:return 30;case 12:return 25;
    case 14:return 10;case 15:return 20;case 20:case 22:return 125;case 31:return 100;default:return 10;}
}
MissionResult missionResult(const Campaign& game){
    const auto& factors=game.mission.scoring;MissionResult result;
    result.timePoints=std::max(0,factors[4]-game.ticks/30);
    // Preserve Java float arithmetic and truncation, including strict rank boundaries.
    result.killPoints=(static_cast<float>(game.score)/100.f)*factors[5];
    auto damage=static_cast<long long>(game.damageTaken)+(game.coop&&!game.duel.enabled?game.actor(1).damageTaken:0);
    result.damagePenalty=(static_cast<float>(damage)/100.f)*factors[6];
    result.score=static_cast<int>(std::clamp(result.timePoints+result.killPoints-result.damagePenalty,0.f,100.f));
    result.rank=result.score>factors[0]?4:result.score>factors[1]?3:result.score>factors[2]?2:1;
    return result;
}
}
