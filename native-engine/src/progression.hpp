#pragma once
#include "campaign_data.hpp"
namespace lp {
struct Campaign;
void persistCampaignResult(const std::filesystem::path& directory,const Campaign& game);
Json resetCampaignProgress(const std::filesystem::path& directory);
inline Json loadCampaignProgress(const std::filesystem::path& directory){
    auto path=directory/"campaign-v1.json";auto result=std::filesystem::exists(path)?readJson(path):Json::object();
    auto imported=directory/"progress.json";
    auto legacy=std::filesystem::exists(imported)?readJson(imported):Json::object();
    auto available=legacy.value("missionAvailability",Json::array()),ranks=legacy.value("missionRanks",Json::array());
    for(int i=0;i<36;i++){
        auto& record=result["missions"][missionId(i+1).key()];if(!record.is_object())record=Json::object();
        if(!record.contains("unlocked"))record["unlocked"]=i<static_cast<int>(available.size())&&available[i].is_boolean()?available[i].get<bool>():i<2;
        if(!record.contains("bestRank")&&i<static_cast<int>(ranks.size())&&ranks[i].is_number_integer())record["bestRank"]=std::clamp(ranks[i].get<int>(),0,4);
    }
    return result;
}
inline bool missionAvailable(const Json& progress,const TestingOptions& testing,MissionId id){
    int override=testing.availability.at(missionOrdinal(id)-1);if(override>=0)return override!=0;
    return progress.value("missions",Json::object()).value(id.key(),Json::object()).value("unlocked",missionOrdinal(id)<=2);
}
inline int displayedRank(const Json& progress,const TestingOptions& testing,MissionId id){
    int override=testing.ranks.at(missionOrdinal(id)-1);if(override>=0)return override;
    return std::clamp(progress.value("missions",Json::object()).value(id.key(),Json::object()).value("bestRank",0),0,4);
}
}
