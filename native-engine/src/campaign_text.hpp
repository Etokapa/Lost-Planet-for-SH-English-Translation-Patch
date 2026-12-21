#pragma once
#include "campaign_data.hpp"
#include "locale.hpp"
#include <sstream>
#include <iomanip>

namespace lp {
struct Briefing {std::string title,goal,message;};
inline std::string areaDescription(const Json& texts,int chapter){
    constexpr auto key="lp_area.txt";
    auto records=gameTextRecords(key,texts.value(key,std::string{}));std::string result;
    // DbReader skips empty separators but counts a space-only record. Apply
    // PO overrides first so their physical file line numbers stay stable.
    std::erase_if(records,[](const auto& record){return record.empty();});
    size_t start=5*static_cast<size_t>(chapter-1);
    for(size_t i=start;i<records.size()&&i<start+5;++i){if(i>start)result+='\n';result+=records[i];}
    return result;
}
inline std::string menuDescription(const Json& texts,const std::string& key,const char* fallback){
    if(!texts.contains(key))return fallback;
    std::istringstream records(texts.at(key).get<std::string>());std::string line,result;size_t ordinal=0;
    while(std::getline(records,line)){std::istringstream row(line);std::string kind,value;row>>kind;
        if(kind!="LTEXT")continue;if(!(row>>std::quoted(value)))continue;
        value=gameRcText(key,"LTEXT",ordinal++,value);
        for(size_t at=0;(at=value.find("/n",at))!=std::string::npos;)value.replace(at,2,"\n");
        if(!result.empty())result+='\n';result+=value;
    }return result.empty()?fallback:result;
}
inline Briefing missionBriefing(const Json& texts,MissionId id){
    auto key="lp_mission.jar!/lp_mission_"+std::to_string(id.chapter)+".txt";
    auto records=gameTextRecords(key,texts.at(key).get<std::string>());std::vector<std::string> lines;
    // DbReader skips CR/LF separators, but space-only records are significant.
    for(auto& line:records)if(!line.empty())lines.push_back(std::move(line));
    size_t start=static_cast<size_t>(id.stage-1)*8;if(start+8>lines.size())throw std::runtime_error("Incomplete mission briefing: "+id.key());
    auto join=[&](size_t begin,size_t end){std::string result;for(size_t i=begin;i<end;i++){
        auto value=lines[i];for(size_t pos=0;(pos=value.find("\xE3\x80\x80",pos))!=std::string::npos;)value.replace(pos,3," ");
        auto first=value.find_first_not_of(" \t"),last=value.find_last_not_of(" \t");if(first==std::string::npos)continue;
        if(!result.empty())result+=' ';result+=value.substr(first,last-first+1);
    }return result;};
    return {lines[start],join(start+1,start+3),join(start+3,start+8)};
}
inline std::string resultNarrative(const Json& texts,MissionId id,bool success){
    auto kind=success?"suc":"fal";auto key=std::string(kind)+".jar!/lp_mission_"+kind+"_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".txt";
    auto records=gameTextRecords(key,texts.value(key,std::string{}));
    while(!records.empty()&&records.back().find_first_not_of(" \t")==std::string::npos)records.pop_back();
    std::string result;for(const auto& line:records){if(!result.empty())result+='\n';result+=line;}return result;
}
inline std::string missionDetail(const Json& texts,MissionId id){
    auto key="lp_message.jar!/lp_message_"+std::to_string(id.chapter)+"_"+std::to_string(id.stage)+".txt";
    auto records=gameTextRecords(key,texts.value(key,std::string{}));std::string result;
    for(size_t i=1;i<records.size();++i){if(i>1)result+='\n';result+=records[i];}return result;
}
}
