#include "profile.hpp"
#include "state_codec.hpp"
#include "progression.hpp"
#include <fstream>
#include <iostream>
#include <chrono>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void binary(const std::filesystem::path& path,const std::vector<unsigned char>& bytes){std::filesystem::create_directories(path.parent_path());std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());if(!out)throw std::runtime_error("Cannot create isolated save fixture");}
std::vector<unsigned char> save(bool wrapped,int stages){
    size_t base=wrapped?64:0;std::vector<unsigned char> bytes(92160+base);
    if(wrapped){bytes[1]=104;bytes[2]=1;}
    auto be=[&](size_t offset,int value){auto v=static_cast<std::uint32_t>(value);for(int n=0;n<4;n++)bytes[base+offset+n]=static_cast<unsigned char>(v>>(24-n*8));};
    be(4294,12345);be(4330,12345);be(4162,12345);be(4334,1);be(4298,stages);bytes[base+4167]=4;return bytes;
}
int main(int argc,char** argv){try{
    bool fixture=argc==3&&std::string(argv[1])=="--fixture";
    auto root=fixture?std::filesystem::absolute(argv[2]):std::filesystem::absolute(argv[0]).parent_path()/"test-data"/("profile-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto legacy=root/"legacy/LostPlanetSH",p1=root/"native/Player1",p2=root/"native/Player2";
    auto raw=save(false,3),wrapped=save(true,1);
    auto source1=legacy/"native-runtime/Player1/sp/Lost_Planet.sp",source2=legacy/"native-runtime/Player2/sp/Lost_Planet.sp";
    binary(source1,raw);binary(source2,wrapped);
    lp::writeJson(legacy/"profiles/Player1/native-config.json",{{"playerId","SAME12345678"},{"unknown",123},{"display",{{"orientation","portrait"}}}});
    lp::writeJson(legacy/"profiles/Player2/native-config.json",{{"playerId","SAME12345678"},{"unknown",456}});
    if(fixture){lp::writeJson(root/"expected.json",{{"Player1",lp::sha256(raw)},{"Player2",lp::sha256(wrapped)}});return 0;}
    auto first=lp::importLegacyProfile(legacy,"Player1",p1),second=lp::importLegacyProfile(legacy,"Player2",p2);
    check(first.configuration&&first.snapshot&&first.progress&&second.configuration&&second.snapshot&&second.progress,"Fresh profile import incomplete");
    check(lp::readBinary(source1)==raw&&lp::readBinary(source2)==wrapped,"Import modified original SP");
    auto progress=lp::readJson(p1/"progress.json");check(progress["sourceSaveSha256"]==lp::sha256(raw)&&progress["importVersion"]==1,"Import not bound to its preserved snapshot");
    check(progress["missionAvailability"][2]==true&&progress["missionAvailability"][3]==false&&progress["missionRanks"][0]==4,"Raw SP fields decoded incorrectly");
    check(lp::readJson(p2/"progress.json")["missionAvailability"][1]==false,"Wrapped SP header decoded incorrectly");
    auto configuration=lp::Config::load(p1/"config.json");lp::ensureProfileIdentity(configuration,p1);configuration.save(p1/"config.json");
    auto other=lp::Config::load(p2/"config.json");lp::ensureProfileIdentity(other,p2);other.save(p2/"config.json");
    check(configuration.playerId.size()==12&&other.playerId.size()==12&&configuration.playerId!=other.playerId,"Imported profiles share an ID");
    auto id=configuration.playerId;lp::ensureProfileIdentity(configuration,p1);check(configuration.playerId==id&&configuration.orientation=="portrait"&&lp::readJson(p1/"config.json")["unknown"]==123,"Stable identity/orientation/unknown settings changed");
    check(configuration.npcTorsoAiming&&other.npcTorsoAiming,"Existing profiles did not enable native torso aiming by default");
    configuration.npcTorsoAiming=false;configuration.save(p1/"config.json");
    check(!lp::Config::load(p1/"config.json").npcTorsoAiming&&lp::Config::load(p2/"config.json").npcTorsoAiming&&lp::readJson(p1/"config.json")["unknown"]==123,"Torso setting did not persist independently or damaged unknown fields");
    auto native=lp::loadCampaignProgress(p1);check(native["missions"]["1-3"]["unlocked"]==true&&native["missions"]["1-1"]["bestRank"]==4,"Imported data not consumed by normal campaign selector");
    lp::writeJson(p1/"campaign-v1.json",{{"schemaVersion",1},{"unknown",789},{"missions",{{"1-1",{{"bestRank",2},{"unlocked",false}}}}}});
    native=lp::loadCampaignProgress(p1);check(native["missions"]["1-1"]["bestRank"]==2&&native["missions"]["1-1"]["unlocked"]==false&&native["unknown"]==789,"Import superseded native progress");
    binary(source1,save(false,4));auto priorConfig=lp::readJson(p1/"config.json");
    auto repeated=lp::importLegacyProfile(legacy,"Player1",p1);check(!repeated.configuration&&!repeated.snapshot&&!repeated.progress&&lp::readJson(p1/"config.json")==priorConfig&&lp::readJson(p1/"progress.json")==progress&&lp::readBinary(p1/"original-save.sp")==raw,"Repeated import replaced existing data");
    lp::writeJson(p1/"campaign-coop-v1.json",{{"sentinel",1}});
    auto beforeReset=lp::readJson(p1/"campaign-v1.json");
    auto reset=lp::resetCampaignProgress(p1);
    check(reset==lp::loadCampaignProgress(p1)&&reset["unknown"]==789&&reset["missions"]["1-1"]["unlocked"]==true&&
          reset["missions"]["1-1"]["bestRank"]==0&&reset["missions"]["1-3"]["unlocked"]==false,"Mission reset failed or fell back to imported progress");
    bool backedUp=false;
    for(const auto& file:std::filesystem::directory_iterator(p1))
        if(file.path().filename().string().starts_with("campaign-before-reset-"))backedUp|=lp::readJson(file.path())==beforeReset;
    check(backedUp&&lp::readJson(p1/"progress.json")==progress&&lp::readJson(p1/"config.json")==priorConfig&&
          lp::readJson(p1/"campaign-coop-v1.json")["sentinel"]==1,"Mission reset lost the backup or changed unrelated profile data");
    auto interrupted=root/"partial/Player1";binary(interrupted/"original-save.sp",raw);auto resumed=lp::importLegacyProfile(legacy,"Player1",interrupted);
    check(resumed.progress&&lp::readJson(interrupted/"progress.json")["sourceSaveSha256"]==lp::sha256(raw)&&lp::readJson(interrupted/"progress.json")["missionAvailability"][3]==false,"Resumed import mixed a newer source with the retained snapshot");
    auto bad=root/"bad/Player1";binary(bad/"original-save.sp",{0,1,2});check(!lp::importLegacyProfile(legacy,"Player1",bad).progress&&!std::filesystem::exists(bad/"progress.json"),"Truncated retained save fabricated progress");
    bool rejected=false;try{lp::importLegacyProfile(legacy,"../Player1",root/"invalid");}catch(...){rejected=true;}check(rejected,"Invalid import profile accepted");
    other.playerId="invalid";lp::ensureProfileIdentity(other,p2);check(other.playerId.size()==12,"Malformed imported player ID retained");
    std::cout<<"Raw/wrapped SP import, interrupted import, hashes, idempotence, independent IDs, native precedence and source preservation passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
