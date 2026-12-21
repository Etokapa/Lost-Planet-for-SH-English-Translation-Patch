#include "campaign.hpp"
#include "campaign_data.hpp"
#include "state_codec.hpp"
#include <iostream>
void check(bool value,const char* text){if(!value)throw std::runtime_error(text);}
int main(int argc,char** argv){try{
    check(argc==4,"Supply assets, accepted tape directory and NEW output directory");
    std::filesystem::path assets=argv[1],baseline=argv[2],output=argv[3];
    check(std::filesystem::absolute(baseline).lexically_normal()!=std::filesystem::absolute(output).lexically_normal(),"Never overwrite baseline evidence");
    auto manifest=lp::readJson(assets/"manifest.json");auto fingerprint=lp::gameplayFingerprint(assets,manifest);lp::Json reports=lp::Json::array();
    lp::Mission sample;lp::MissionEnemy dummy;dummy.type=10;sample.enemies.push_back(dummy);lp::Campaign defaults;defaults.reset(sample,{});
    auto defaultCyclops=lp::campaignState(defaults).at("enemies").at(0).at("cyclops");
    std::map<int,lp::CollisionWorld> worlds;
    for(int ordinal=1;ordinal<=36;ordinal++){
        auto id=lp::missionId(ordinal);auto record=lp::readJson(baseline/(id.key()+"-result.json")),tape=lp::readJson(baseline/(id.key()+"-inputs.json"));
        check(record.at("completed")&&!record.at("forcedStateEdits").get<bool>()&&!record.at("assisted").get<bool>(),"Baseline must be an ordinary complete route");
        check(record.at("gameplaySha256")==fingerprint&&record.at("inputSha256")==lp::sha256(lp::Json::to_cbor(tape)),"Baseline tape/assets hash mismatch");
        auto expected=record.at("world");int priorSchema=expected.at("schema");
        check(priorSchema==15||priorSchema==16,"Unsupported baseline schema; do not discard unknown state fields");
        if(priorSchema==15){
            for(auto& enemy:expected.at("enemies")){check(enemy.at("definition").at("type")!=23&&!enemy.contains("cyclops"),"Schema upgrade only applies to campaigns without Cyclops");enemy["cyclops"]=defaultCyclops;}
            expected["schema"]=lp::nativeStateVersion;
        }
        auto mission=lp::Mission::decode(lp::readBinary(assets/lp::assetByKey(manifest.at("assets"),"mission.jar!/mis_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".mdt").at("file").get<std::string>()));
        if(!worlds.contains(mission.map))worlds[mission.map]=lp::CollisionWorld::decode(lp::readBinary(assets/lp::assetByKey(manifest.at("assets"),"stage.jar!/stage"+std::to_string(mission.map+1)+"Area1.elv").at("file").get<std::string>()));
        auto& world=worlds.at(mission.map);lp::Campaign game;game.reset(mission,world);game.missionKey=id.key();bool coop=record.at("coop");if(coop)game.enableCoop(world);
        for(int type:{10,11,20})if(std::any_of(game.enemies.begin(),game.enemies.end(),[&](const auto& enemy){return enemy.definition.type==type;}))game.hitTracks.load(assets,manifest,type);
        auto decode=[](const lp::Json& row){check(row.is_array()&&row.size()==6,"Malformed accepted input");return lp::CampaignInput{row[0],row[1],row[2],row[3],row[4],row[5]};};
        auto step=[&](lp::Campaign& target,size_t index){auto& row=tape.at(index);target.tick(world,decode(coop?row.at(0):row),coop?decode(row.at(1)):lp::CampaignInput{});target.cues.clear();};
        lp::Json checkpoint;for(size_t i=0;i<tape.size();i++){if(i==tape.size()/2)checkpoint=lp::campaignState(game);step(game,i);}
        auto finalState=lp::campaignState(game);if(finalState!=expected){lp::writeJson(output/(id.key()+"-difference.json"),lp::Json::diff(expected,finalState));throw std::runtime_error(id.key()+" accepted tape changed gameplay state");}
        lp::Campaign resumed;resumed.hitTracks=game.hitTracks;lp::restoreCampaignState(resumed,checkpoint);
        for(size_t i=tape.size()/2;i<tape.size();i++)step(resumed,i);check(lp::campaignState(resumed)==finalState,"Current-schema checkpoint continuation diverged");
        for(int actor=0;actor<(coop?2:1);actor++){auto continued=game;lp::CampaignInput confirm{0,0,0,0,lp::Confirm};continued.tick(world,actor==0?confirm:lp::CampaignInput{},actor==1?confirm:lp::CampaignInput{});check(continued.phase==lp::CampaignPhase::Menu,"Accepted route result continuation failed");}
        record["world"]=finalState;record["finalStateSha256"]=lp::sha256(lp::Json::to_cbor(finalState));record["nativeStateVersion"]=lp::nativeStateVersion;
        record["acceptedTapeReplay"]=true;record["baselineStateSchema"]=priorSchema;record["expectedStateUpgrade"]=priorSchema==15?"schema number and unused default Cyclops component only":"none";
        lp::writeJson(output/(id.key()+"-inputs.json"),tape);lp::writeJson(output/(id.key()+"-result.json"),record);reports.push_back(record);
        std::cout<<id.key()<<" accepted ordinary tape, complete state, checkpoint and result continuation matched\n";
    }
    lp::writeJson(output/"report.json",reports);return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
