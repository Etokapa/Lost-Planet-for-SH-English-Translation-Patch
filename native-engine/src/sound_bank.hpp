#pragma once
#include <array>
#include <stdexcept>
#include <string_view>
namespace lp {
struct SourceSound {const char* name;int milliseconds;};
// AppSnd.soundFileName[0..24] and AppSndMgr.Init's final timeLenSEs.
inline constexpr std::array<SourceSound,25> sourceEffects{{
    {"lp_se001_1",400},{"lp_se001_2",400},{"lp_se003_1",0},{"lp_se003_2",300},
    {"lp_se006",1600},{"lp_se007",400},{"lp_se009",600},{"lp_se010",600},
    {"lp_se011_1",300},{"lp_se013_1",1200},{"lp_se013_2",1000},{"lp_se014_1",900},
    {"lp_se015_1",600},{"lp_se015_2",400},{"lp_se015_3",1600},{"lp_se017_1",700},
    {"lp_se017_2",1600},{"lp_se022_1",0},{"lp_se022_2",0},{"lp_se023_1",1600},
    {"lp_se024",300},{"lp_se025",4000},{"lp_se026",0},{"lp_se027",1600},{"lp_se004",400}
}};
inline const char* musicName(int index){
    // Verified in the original JAR: PlayBGM indexes AppSnd at index+25.
    // There is no bgm3. Slot 7 is the native result-flow completion cue.
    static constexpr std::array<const char*,8> names{"bgm1","bgm2","bgm4","bgm5","bgm6","missionclear","title","missionclear"};
    if(index<0||index>=static_cast<int>(names.size()))throw std::runtime_error("Invalid music bank index");return names[index];
}
inline int effectDuration(std::string_view name){for(const auto& sound:sourceEffects)if(name==sound.name)return sound.milliseconds;return 2000;}
// Helpetc starts P2P with GmAreaNo=10; GameMain.setSound selects NEVEC.
inline constexpr int pointsDuelMusic=3,pointsDuelResultsMusic=0;
inline int campaignMusic(int request,int chapter){
    // GameMain.setSound: 100 restores area-based music, not mission-clear.
    // The MDT BgmNo header is read but not used by the original selector.
    if(request==100)return chapter<=5?1:3;
    if(request<0||request>6)throw std::runtime_error("Invalid scripted music index");
    return request;
}
}
