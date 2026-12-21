#pragma once
#include "campaign.hpp"
#include "state_codec.hpp"
namespace lp {
inline std::vector<CampaignInput> parseInputTape(const Json& rows){
    if(!rows.is_array()||rows.empty()||rows.size()>180000)throw std::runtime_error("Invalid input tape length");
    std::vector<CampaignInput> tape;tape.reserve(rows.size());
    for(const auto& row:rows){
        if(!row.is_array()||row.size()!=6)throw std::runtime_error("Input tape row must have six fields");
        for(int axis:{0,1,2,5})if(!row[axis].is_number()||!std::isfinite(row[axis].get<double>())||std::abs(row[axis].get<double>())>1)
            throw std::runtime_error("Invalid input tape axis");
        for(int flags:{3,4})if(!row[flags].is_number_integer()||row[flags].get<std::int64_t>()<0||row[flags].get<std::uint64_t>()>0x7ffc0||(row[flags].get<std::uint64_t>()&63))
            throw std::runtime_error("Invalid input tape action flags");
        tape.push_back({row[0],row[1],row[2],row[3],row[4],row[5]});
    }return tape;
}
inline std::vector<CampaignInput> loadInputTape(const std::filesystem::path& path){
    if(std::filesystem::file_size(path)>16*1024*1024)throw std::runtime_error("Input tape exceeds 16 MiB");
    return parseInputTape(readJson(path));
}
// Render integration selects localized event strings and chapter music. Neither
// affects simulation. Keep every other serialized field in the comparison.
inline Json comparableReplayState(Json state){
    state.at("mission").at("music")=0;
    for(auto& event:state.at("mission").at("events"))event.at("text")="";
    return state;
}
}
