#include "sound_bank.hpp"
#include "campaign.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    check(std::string_view(lp::musicName(2))=="bgm4"&&std::string_view(lp::musicName(3))=="bgm5"&&std::string_view(lp::musicName(4))=="bgm6","Music indices do not match original AppSnd bank");
    check(std::string_view(lp::musicName(5))=="missionclear"&&std::string_view(lp::musicName(6))=="title","Special music bank indices changed");
    check(lp::effectDuration("lp_se014_1")==900&&lp::effectDuration("lp_se013_2")==1000&&lp::effectDuration("lp_se006")==1600,"Effects retain arbitrary prototype truncation");
    check(lp::campaignMusic(100,1)==1&&lp::campaignMusic(100,5)==1&&lp::campaignMusic(100,6)==3&&lp::campaignMusic(100,8)==3,"Automatic area music selector changed");
    for(int index=0;index<=6;index++)check(lp::campaignMusic(index,8)==index,"Scripted music override ignored");
    check(std::string_view(lp::sourceEffects[15].name)=="lp_se017_1","Spider death bank changed");
    check(std::string_view(lp::sourceEffects[22].name)=="lp_se026"&&lp::effectDuration("lp_se026")==0,"Queen death still capped by the phone voice budget");
    for(int index:{-1,8}){bool rejected=false;try{lp::musicName(index);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid music bank index accepted");}
    lp::Mission mission;mission.life=1000;mission.heat=100;mission.weapons[0].type=mission.weapons[1].type=-1;
    mission.objects.push_back({4,100,1,0,0,{}});mission.events.push_back({1,7,{0,21,0,0,0,0},0,{}});mission.triggers.push_back({1,0,7,{1,0,0,0,0,0},1});
    lp::CollisionWorld world;lp::Campaign game;game.reset(mission,world);game.tick(world,{});
    check(game.cues.size()==1&&game.cues[0].kind==lp::Cue::SourceEffect&&game.cues[0].weapon==21&&game.mission.music==0,"Original MDT effect event was ignored or changed music");
    game.cues.clear();game.tick(world,{});check(game.cues.empty(),"One-shot MDT effect repeated");
    if(argc>1){std::filesystem::path root=argv[1];auto manifest=lp::readJson(root/"manifest.json");
        const auto& queen=lp::assetByKey(manifest["sounds"],"sound.jar!/lp_se026.mld");
        check(queen.at("frames").get<int>()>queen.at("sampleRate").get<int>()*3/10,"Queen death PCM was truncated during asset conversion");
        auto available=[&](const char* name){const auto& entry=lp::assetByKey(manifest["sounds"],"sound.jar!/"+std::string(name)+".mld");check(std::filesystem::is_regular_file(root/entry["file"].get<std::string>()),"Referenced PCM sound is missing");};
        for(const auto& effect:lp::sourceEffects)available(effect.name);for(int index=0;index<8;index++)available(lp::musicName(index));
        int missions=0;for(const auto& entry:manifest["assets"]){auto key=entry.at("key").get<std::string>();if(!key.ends_with(".mdt"))continue;
            auto source=lp::Mission::decode(lp::readBinary(root/entry.at("file").get<std::string>()));++missions;
            for(const auto& event:source.events)if(event.type==7){if(event.parameters[0]==0){check(event.parameters[1]>=0&&event.parameters[1]<25,"MDT refers to unknown effect");available(lp::sourceEffects[event.parameters[1]].name);}
                else if(event.parameters[0]==1)available(lp::musicName(lp::campaignMusic(event.parameters[1],1)));}}
        check(missions==37,"Did not validate audio events in all campaign/arena MDT files");}
    std::cout<<"Original non-sequential BGM bank, effect durations and one-shot MDT audio dispatch passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
