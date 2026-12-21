#include "profile.hpp"
#include "mission.hpp"
#include "state_codec.hpp"
#include <random>
namespace lp {
ProfileImport importLegacyProfile(const std::filesystem::path& root,const std::string& profile,const std::filesystem::path& destination){
    if(profile!="Player1"&&profile!="Player2")throw std::runtime_error("Invalid profile import name");
    std::filesystem::create_directories(destination);ProfileImport report;
    auto configuration=root/"profiles"/profile/"native-config.json",source=root/"native-runtime"/profile/"sp/Lost_Planet.sp";
    if(std::filesystem::is_regular_file(configuration)&&!std::filesystem::exists(destination/"config.json")){
        std::filesystem::copy_file(configuration,destination/"config.json");report.configuration=true;}
    auto snapshot=destination/"original-save.sp";
    if(std::filesystem::is_regular_file(source)&&!std::filesystem::exists(snapshot)){
        std::filesystem::copy_file(source,snapshot);report.snapshot=true;}
    if(!std::filesystem::is_regular_file(snapshot)||std::filesystem::exists(destination/"progress.json"))return report;
    // Bound an untrusted local save before allocation. A rejected save remains
    // recoverable as original-save.sp; ordinary new-game defaults still work.
    auto size=std::filesystem::file_size(snapshot);if(size<92160||size>16*1024*1024)return report;
    auto bytes=readBinary(snapshot);size_t header=bytes.size()>=92224&&bytes[0]==0&&bytes[1]==104&&bytes[2]==1&&bytes[3]==0?64:0;
    auto be=[&](size_t offset){offset+=header;return std::bit_cast<std::int32_t>((std::uint32_t(bytes.at(offset))<<24)|(std::uint32_t(bytes.at(offset+1))<<16)|(std::uint32_t(bytes.at(offset+2))<<8)|bytes.at(offset+3));};
    if(be(4294)!=12345||be(4330)!=12345)return report;
    Json progress={{"schemaVersion",1},{"importVersion",1},{"importedFrom","original-save.sp"},{"sourceSaveSha256",sha256(bytes)}};
    const std::array totals{4,3,4,4,5,4,6,6};int areas=std::clamp(be(4334),1,8),mission=0;
    Json availability=Json::array(),ranks=Json::array();
    for(int area=0;area<8;area++)for(int stage=0;stage<totals[area];stage++){
        availability.push_back(area<areas&&stage<std::clamp(be(4298+area*4),0,totals[area]));
        size_t offset=header+4166+mission++*2;
        ranks.push_back(be(4162)==12345?std::clamp((int(bytes.at(offset))<<8)|bytes.at(offset+1),0,4):0);}
    progress["missionAvailability"]=availability;progress["missionRanks"]=ranks;writeJson(destination/"progress.json",progress);report.progress=true;return report;
}
void ensureProfileIdentity(Config& config,const std::filesystem::path& directory){
    bool valid=config.playerId.size()==12&&std::all_of(config.playerId.begin(),config.playerId.end(),[](unsigned char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');});
    std::string otherId;
    auto name=directory.filename().string();if(name=="Player1"||name=="Player2"){
        auto other=directory.parent_path()/(name=="Player1"?"Player2":"Player1")/"config.json";
        if(std::filesystem::is_regular_file(other))try{auto value=readJson(other);if(value.contains("playerId")&&value["playerId"].is_string())otherId=value["playerId"].get<std::string>();}catch(const std::exception&){}
    }
    if(valid&&config.playerId!=otherId)return;
    std::random_device random;constexpr char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    do{config.playerId.clear();for(int i=0;i<12;i++)config.playerId+=alphabet[random()%32];}while(config.playerId==otherId);
}
}
