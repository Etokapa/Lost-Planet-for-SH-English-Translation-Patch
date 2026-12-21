#include "records.hpp"
#include "campaign_data.hpp"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#define NOMINMAX
#include <Windows.h>
namespace lp {
namespace {
Json checkpointDocument(const std::filesystem::path& path){
    if(std::filesystem::file_size(path)>16*1024*1024)throw std::runtime_error("Native checkpoint exceeds 16 MiB; original preserved");
    auto document=decodeBoundedCbor(readBinary(path));if(document.at("schema")!=1||document.at("stateVersion")!=nativeStateVersion)throw std::runtime_error("Unsupported checkpoint version; original preserved");return document;
}
std::string utc(){auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());std::tm time{};gmtime_s(&time,&now);char output[32]{};std::strftime(output,sizeof(output),"%Y-%m-%d %H:%M:%S UTC",&time);return output;}
}
void saveNativeCheckpoint(const std::filesystem::path& path,const Campaign& game,int mission,const std::string& engine,const std::string& assets){
    if(!game.coop||game.duel.enabled||mission<1||mission>36||game.missionKey!=missionId(mission).key())throw std::runtime_error("Checkpoint requires a shared campaign mission");
    if(engine.size()!=64||assets.size()!=64)throw std::runtime_error("Checkpoint build identity is missing");
    if(std::filesystem::exists(path))(void)checkpointDocument(path);
    auto state=campaignState(game);auto hash=sha256(Json::to_cbor(state));
    Json document{{"schema",1},{"stateVersion",nativeStateVersion},{"engine",engine},{"assets",assets},{"mission",mission},{"savedUtc",utc()},{"hash",hash},{"game",std::move(state)}};
    auto bytes=Json::to_cbor(document);if(bytes.size()>16*1024*1024)throw std::runtime_error("Checkpoint exceeds 16 MiB");
    std::filesystem::create_directories(path.parent_path());auto pending=path;pending+=".pending";
    {std::ofstream file(pending,std::ios::binary|std::ios::trunc);file.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));file.close();if(!file)throw std::runtime_error("Cannot write native checkpoint; previous checkpoint preserved");}
    if(!MoveFileExW(pending.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot commit checkpoint; previous checkpoint preserved");
}
NativeCheckpoint loadNativeCheckpoint(const std::filesystem::path& path,const std::string& engine,const std::string& assets){
    auto document=checkpointDocument(path);if(document.at("engine")!=engine||document.at("assets")!=assets)throw std::runtime_error("Checkpoint belongs to a different engine/gameplay asset build; original preserved");
    int mission=document.at("mission");if(mission<1||mission>36||document.at("game").at("missionKey")!=missionId(mission).key())throw std::runtime_error("Checkpoint mission is invalid");
    if(sha256(Json::to_cbor(document.at("game")))!=document.at("hash").get<std::string>())throw std::runtime_error("Checkpoint checksum mismatch");
    Campaign validated;restoreCampaignState(validated,document.at("game"));if(!validated.coop||validated.duel.enabled)throw std::runtime_error("Checkpoint is not campaign co-op");
    return {mission,document.at("game")};
}
Json loadMatchHistory(const std::filesystem::path& path){
    if(!std::filesystem::exists(path))return {{"schema",1},{"records",Json::array()}};
    if(std::filesystem::file_size(path)>8*1024*1024)throw std::runtime_error("Match history exceeds safety limit; original preserved");
    auto document=readJson(path);if(document.at("schema")!=1||!document.at("records").is_array()||document.at("records").size()>500)throw std::runtime_error("Unsupported/invalid match history; original preserved");
    for(const auto& record:document["records"]){if(!record.is_object())throw std::runtime_error("Malformed history record; original preserved");
        for(const char* key:{"event","utc","mode","mission","outcome"})if(!record.contains(key)||!record[key].is_string()||record[key].get_ref<const std::string&>().size()>256)throw std::runtime_error("Malformed history field; original preserved");}
    return document;
}
void recordMatch(const std::filesystem::path& path,const Campaign& game,int localActor,const std::string& eventId,const std::string& engine,const std::string& assets,double peerRtt,bool splitScreen){
    if(!game.coop||localActor<0||localActor>1||eventId.empty()||eventId.size()>256)return;
    bool finished=game.duel.enabled?game.duel.winner>=-1:game.missionCompleted||game.pendingFailure||game.phase==CampaignPhase::Failed;if(!finished)return;
    auto document=loadMatchHistory(path);auto& records=document["records"];
    if(std::any_of(records.begin(),records.end(),[&](const Json& record){return record.value("event",std::string{})==eventId;}))return;
    std::string mode=game.duel.enabled?(game.duel.training?"training":"versus"):"coop";
    std::string outcome=game.duel.enabled?(game.duel.winner<0?"draw":game.duel.winner==localActor?"win":"loss"):game.missionCompleted?"complete":"failed";
    Json players=Json::array();for(int id=0;id<2;id++){const auto& actor=game.actor(id);players.push_back({{"health",actor.health},{"teng",actor.heat/1000},{"shots",actor.shots},{"hits",actor.hits},{"damageTaken",actor.damageTaken},{"points",game.duel.points[id]},{"deaths",game.duel.deaths[id]}});}
    Json record{{"event",eventId},{"utc",utc()},{"mode",mode},{"mission",game.missionKey},{"outcome",outcome},{"localActor",localActor},{"seconds",game.seconds},{"kills",game.kills},{"posts",game.activePosts()},{"assisted",game.assisted},
        {"players",std::move(players)},{"peerRttMs",peerRtt>=0?Json(peerRtt):Json(nullptr)},{"engine",engine},{"assets",assets},{"verification","local/client-authoritative"}};
    if(splitScreen)record["playStyle"]="split-screen";
    if(!game.duel.enabled){
        for(int id=0;id<2;++id){record["players"][id]["kills"]=game.actor(id).personalKills;
            record["players"][id]["dataPosts"]=std::count_if(game.posts.begin(),game.posts.end(),[&](const auto& post){return post.active&&post.owner==id;});}
        if(game.missionCompleted){auto score=missionResult(game);record["teamScore"]=score.score;record["teamRank"]=score.rank;}
    }
    records.insert(records.begin(),std::move(record));if(records.size()>500)records.erase(records.begin()+500,records.end());writeJson(path,document);
}
}
