#pragma once
#include "mission.hpp"

namespace lp {
inline constexpr std::array<int,8> chapterMissionCounts{4,3,4,4,5,4,6,6};
struct MissionId {int chapter{},stage{};std::string key()const{return std::to_string(chapter)+"-"+std::to_string(stage);}};
inline MissionId missionId(int ordinal){
    if(ordinal<1||ordinal>36)throw std::runtime_error("Campaign mission out of range");
    for(int chapter=0;chapter<8;chapter++){if(ordinal<=chapterMissionCounts[chapter])return {chapter+1,ordinal};ordinal-=chapterMissionCounts[chapter];}
    throw std::runtime_error("Invalid campaign mission");
}
inline int missionOrdinal(MissionId id){
    if(id.chapter<1||id.chapter>8||id.stage<1||id.stage>chapterMissionCounts[id.chapter-1])throw std::runtime_error("Invalid campaign ID");
    int result=id.stage;for(int i=0;i<id.chapter-1;i++)result+=chapterMissionCounts[i];return result;
}
struct MissionAdvance {MissionId selection;int destination;};
// SceneMG.SetNextMission: 0 = next briefing, 1 = chapter list, 2 = title.
inline MissionAdvance advanceMission(MissionId id){
    missionOrdinal(id);
    if(id.stage<chapterMissionCounts[id.chapter-1])return {{id.chapter,id.stage+1},0};
    if(id.chapter<8)return {{id.chapter+1,1},1};
    return {{1,1},2};
}
inline MissionId resultMenuSelection(MissionId id,bool completed){
    return completed?advanceMission(id).selection:id;
}
inline int resultMenuDestination(MissionId id,bool completed){
    return completed?advanceMission(id).destination:0;
}
struct StageAssets {const char* model;std::vector<std::string> textures;};
inline const StageAssets& stageAssets(int map){
    static const std::array<StageAssets,8> stages{{
        {"stage1-1.mbac",{"stage1-1_01.bmp","stage1-1_02.bmp"}},
        {"stage1-2.mbac",{"stage1-2.bmp"}},
        {"stage1-3.mbac",{"stage1-1_01.bmp","stage1-1_02.bmp"}},
        {"stage1-4.mbac",{"stage1-4.bmp"}},
        {"stage1-7.mbac",{"stage1-7.bmp"}},
        {"stage2-1.mbac",{"stage2-1.bmp"}},
        {"stage2-2.mbac",{"stage2-2_1.bmp","stage2-2_2.bmp","stage2-2_3.bmp"}},
        {"stage2-3.mbac",{"stage2-3_1.bmp","stage2-3_2.bmp"}}
    }};
    if(map<0||map>=8)throw std::runtime_error("Invalid world map index");return stages[map];
}
}
