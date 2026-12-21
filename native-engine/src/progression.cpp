#include "progression.hpp"
#include "campaign.hpp"
#include <chrono>
namespace lp {
Json resetCampaignProgress(const std::filesystem::path& directory){
    auto path=directory/"campaign-v1.json";
    Json progress=Json::object();
    if(std::filesystem::exists(path)){
        progress=readJson(path);
        auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
        std::filesystem::copy_file(path,directory/("campaign-before-reset-"+std::to_string(stamp)+".json"));
    }
    // Write every unlock/rank explicitly so preserved legacy imports cannot
    // resurrect progress on the next load.
    progress["schemaVersion"]=1;progress["missions"]=Json::object();
    for(int i=1;i<=36;i++)progress["missions"][missionId(i).key()]={{"unlocked",i<=2},{"bestRank",0}};
    writeJson(path,progress);return progress;
}
void persistCampaignResult(const std::filesystem::path& directory,const Campaign& game){
    if(!game.missionCompleted)return;
    auto filename=game.coop?(game.assisted?"campaign-coop-assisted-v1.json":"campaign-coop-v1.json"):
        game.assisted?"campaign-assisted-v1.json":"campaign-v1.json";
    auto path=directory/filename;
    if(!game.coop&&!game.assisted&&!std::filesystem::exists(path))writeJson(path,loadCampaignProgress(directory));
    saveCampaignResult(path,game);
    if(game.coop&&!game.assisted){auto progress=loadCampaignProgress(directory);progress["schemaVersion"]=1;
        progress["missions"][game.missionKey]["unlocked"]=true;
        auto dash=game.missionKey.find('-');if(dash==std::string::npos)throw std::runtime_error("Invalid completed mission key");
        int ordinal=missionOrdinal({std::stoi(game.missionKey.substr(0,dash)),std::stoi(game.missionKey.substr(dash+1))});
        if(ordinal<36)progress["missions"][missionId(ordinal+1).key()]["unlocked"]=true;
        writeJson(directory/"campaign-v1.json",progress);
    }
}
}
